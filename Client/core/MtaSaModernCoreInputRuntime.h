#pragma once

#if defined(MTA_SAMODERN_CORE_INPUT)

#include "CKeyBinds.h"
#include "MtaSaModernGameModuleClient.h"
#include "MtaSaModernInputController.h"
#include "MtaSaModernCoreKeyBindAdapter.h"

#include <algorithm>
#include <vector>

/*
 * Owns the Core-side input callback lifetime.
 *
 * The module handle is borrowed: the loader that supplied it must keep the
 * DLL loaded until Shutdown() returns true. The module is expected to have
 * already been started by the host process; this owner only binds its API
 * table and registers the Core's pad observer.
 *
 * Explicit Shutdown is mandatory before destroying this object or unloading
 * the module. All methods run on the game thread.
 */
class MtaSaModernCoreInputRuntime
{
public:
    MtaSaModernCoreInputRuntime() noexcept
        : m_adapter(&m_controller)
    {
    }

    MtaSaModernCoreInputRuntime(const MtaSaModernCoreInputRuntime&) = delete;
    MtaSaModernCoreInputRuntime& operator=(const MtaSaModernCoreInputRuntime&) = delete;
    MtaSaModernCoreInputRuntime(MtaSaModernCoreInputRuntime&&) = delete;
    MtaSaModernCoreInputRuntime& operator=(MtaSaModernCoreInputRuntime&&) = delete;

    bool Attach(
        void* loadedModuleHandle,
        CKeyBinds& keyBinds,
        bool gameplayActive,
        MtaSaModernFrameHandler frameBeginHandler = nullptr,
        void* frameBeginUser = nullptr,
        MtaSaModernFrameHandler padUpdatedHandler = nullptr,
        void* padUpdatedUser = nullptr) noexcept
    {
        if (m_attached || m_controller.IsRegistered() || !loadedModuleHandle)
            return false;

        constexpr uint64_t requiredCapabilities =
            MTA_SAMODERN_CAP_LIFECYCLE |
            MTA_SAMODERN_CAP_FRAME_CALLBACKS |
            MTA_SAMODERN_CAP_LOCAL_PLAYER |
            MTA_SAMODERN_CAP_STREAMING |
            MTA_SAMODERN_CAP_MODEL_REFERENCES |
            MTA_SAMODERN_CAP_LOCAL_PAD_INPUT |
            MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK |
            MTA_SAMODERN_CAP_CONTROLLER_CONFIG |
            MTA_SAMODERN_CAP_GAME_STATE;

        MtaSaModernGameModuleApiError error = MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE;
        if (!m_client.BindFromModule(
                loadedModuleHandle, requiredCapabilities, &error))
            return false;

        m_controller.SetGameplayActive(gameplayActive);
        if (m_controller.Attach(&m_client) != MTA_SAMODERN_OK ||
            m_controller.Register(
                frameBeginHandler, frameBeginUser,
                padUpdatedHandler, padUpdatedUser) != MTA_SAMODERN_OK)
        {
            m_client.Reset();
            return false;
        }

        if (!keyBinds.AttachModernInputAdapter(&m_adapter))
        {
            // Keep the client and controller alive if callback removal fails.
            if (m_controller.Unregister() == MTA_SAMODERN_OK)
                m_client.Reset();
            else
                m_cleanupPending = true;
            return false;
        }

        m_keyBinds = &keyBinds;
        m_attached = true;
        m_cleanupPending = false;
        return true;
    }

    bool Shutdown() noexcept
    {
        // Stop touching the live pad before attempting callback removal. If
        // removal fails, the still-registered callback remains inert and safe.
        m_controller.SetGameplayActive(false);

        if (m_keyBinds)
        {
            m_keyBinds->DetachModernInputAdapter();
            m_keyBinds = nullptr;
        }

        if (m_controller.IsRegistered() &&
            m_controller.Unregister() != MTA_SAMODERN_OK)
        {
            // The host may have shut down first. Its shutdown sequence
            // removes the callback table and flushes every model lease before
            // the module session reports STOPPED. Only then is local callback
            // and lease bookkeeping safe to abandon.
            if (!AbandonIfHostStopped())
            {
                m_cleanupPending = true;
                return false;
            }
            return true;
        }

        // Release only model leases acquired through this Core-owned
        // client. Do this after input callback removal and before dropping
        // the module reference.
        while (!m_modelReferences.empty())
        {
            const MtaSaModernModelReferenceHandle reference = m_modelReferences.back();
            const MtaSaModernResult releaseResult = m_client.ReleaseModelReference(reference);
            if (releaseResult != MTA_SAMODERN_OK && releaseResult != MTA_SAMODERN_INVALID_HANDLE)
            {
                // A host shutdown can race with the final lease release after
                // callback removal. STOPPED guarantees the host already flushed
                // its lease table, so abandoning the remaining handles is safe.
                if (AbandonIfHostStopped())
                    return true;

                m_cleanupPending = true;
                return false;
            }
            m_modelReferences.pop_back();
        }

        m_client.Reset();
        m_attached = false;
        m_cleanupPending = false;
        return true;
    }

    MtaSaModernResult AcquireModelReference(
        uint32_t modelId,
        uint32_t flags,
        MtaSaModernModelReferenceHandle* referenceOut) noexcept
    {
        if (!referenceOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        *referenceOut = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        if (!m_attached || m_cleanupPending)
            return MTA_SAMODERN_NOT_READY;

        MtaSaModernModelReferenceHandle reference = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        const MtaSaModernResult result = m_client.AcquireModelReference(modelId, flags, &reference);
        if (result != MTA_SAMODERN_OK)
            return result;

        try
        {
            m_modelReferences.push_back(reference);
        }
        catch (...)
        {
            m_client.ReleaseModelReference(reference);
            return MTA_SAMODERN_OUT_OF_MEMORY;
        }

        *referenceOut = reference;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult ReleaseModelReference(MtaSaModernModelReferenceHandle reference) noexcept
    {
        if (!m_attached)
            return MTA_SAMODERN_NOT_READY;

        const auto it = std::find(m_modelReferences.begin(), m_modelReferences.end(), reference);
        if (it == m_modelReferences.end())
            return MTA_SAMODERN_INVALID_HANDLE;

        const MtaSaModernResult result = m_client.ReleaseModelReference(reference);
        if (result == MTA_SAMODERN_OK || result == MTA_SAMODERN_INVALID_HANDLE)
            m_modelReferences.erase(it);
        return result;
    }

    void SetGameplayActive(bool active) noexcept
    {
        m_controller.SetGameplayActive(active && !m_cleanupPending);
    }

    MtaSaModernResult SetPaused(bool paused) const noexcept
    {
        if (!m_attached || m_cleanupPending)
            return MTA_SAMODERN_NOT_READY;
        return m_client.SetPaused(paused);
    }

    MtaSaModernResult GetControllerKey(
        uint32_t action, uint32_t controllerType, int32_t* keyOut) const noexcept
    {
        if (!m_attached)
            return MTA_SAMODERN_NOT_READY;
        return m_client.GetControllerKey(action, controllerType, keyOut);
    }

    MtaSaModernResult GetGameState(uint32_t* flagsOut) const noexcept
    {
        if (!m_attached)
            return MTA_SAMODERN_NOT_READY;
        return m_client.GetGameState(flagsOut);
    }

    MtaSaModernResult GetLocalPlayerFlags(uint32_t* flagsOut) const noexcept
    {
        if (!m_attached)
            return MTA_SAMODERN_NOT_READY;
        if (!flagsOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        *flagsOut = 0;

        MtaSaModernEntityHandle player = MTA_SAMODERN_INVALID_ENTITY;
        const MtaSaModernResult playerResult = m_client.GetLocalPlayer(&player);
        if (playerResult != MTA_SAMODERN_OK)
            return playerResult;
        if (player == MTA_SAMODERN_INVALID_ENTITY)
            return MTA_SAMODERN_NOT_READY;

        MtaSaModernEntityState state{};
        const MtaSaModernResult stateResult = m_client.GetEntityState(player, &state);
        if (stateResult != MTA_SAMODERN_OK)
            return stateResult;
        *flagsOut = state.flags;
        return MTA_SAMODERN_OK;
    }

    bool IsAttached() const noexcept { return m_attached && !m_cleanupPending; }
    bool IsCleanupPending() const noexcept { return m_cleanupPending; }
    bool IsCallbackRegistered() const noexcept { return m_controller.IsRegistered(); }

private:
    bool AbandonIfHostStopped() noexcept
    {
        if (m_client.GetState() != MTA_SAMODERN_GAME_MODULE_STATE_STOPPED)
            return false;

        m_controller.AbandonAfterHostShutdown();
        // The host's STOPPED transition follows its own FlushModelReferences.
        m_modelReferences.clear();
        m_client.Reset();
        m_attached = false;
        m_cleanupPending = false;
        return true;
    }

    MtaSaModernGameModuleClient m_client;
    MtaSaModernInputController m_controller;
    MtaSaModernCoreKeyBindAdapter m_adapter;
    CKeyBinds* m_keyBinds = nullptr;
    std::vector<MtaSaModernModelReferenceHandle> m_modelReferences;
    bool m_attached = false;
    bool m_cleanupPending = false;
};

#endif // MTA_SAMODERN_CORE_INPUT
