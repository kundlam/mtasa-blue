#pragma once

#include "MtaSaModernGameModuleClient.h"

/*
 * Bridges the host's frame-begin and post-CPad::UpdatePads callbacks into
 * Core frame phases and a typed, fixed-width controller-state handler. All
 * handlers execute on the host game thread.
 *
 * The bridge does not own the module client. Unregister it successfully
 * before destroying the bridge or unloading the module.
 */
using MtaSaModernPadUpdateHandler = void (*)(
    void* user,
    MtaSaModernControllerState* state,
    const MtaSaModernFrameInfo* frame);
using MtaSaModernFrameHandler = void (*)(
    void* user,
    const MtaSaModernFrameInfo* frame);

class MtaSaModernInputBridge
{
public:
    explicit MtaSaModernInputBridge(
        MtaSaModernGameModuleClient* client = nullptr) noexcept;

    MtaSaModernInputBridge(const MtaSaModernInputBridge&) = delete;
    MtaSaModernInputBridge& operator=(const MtaSaModernInputBridge&) = delete;
    MtaSaModernInputBridge(MtaSaModernInputBridge&&) = delete;
    MtaSaModernInputBridge& operator=(MtaSaModernInputBridge&&) = delete;

    MtaSaModernResult Attach(MtaSaModernGameModuleClient* client) noexcept;
    MtaSaModernResult Register(
        MtaSaModernPadUpdateHandler handler,
        void* user,
        MtaSaModernFrameHandler frameBeginHandler = nullptr,
        void* frameBeginUser = nullptr,
        MtaSaModernFrameHandler padUpdatedHandler = nullptr,
        void* padUpdatedUser = nullptr);
    MtaSaModernResult Unregister();

    // Call only after the module reports STOPPED: the host has already
    // removed its callback table, so no callback can reach this bridge again.
    void AbandonAfterHostShutdown() noexcept
    {
        m_registered = false;
        m_handler = nullptr;
        m_user = nullptr;
        m_frameBeginHandler = nullptr;
        m_frameBeginUser = nullptr;
        m_padUpdatedHandler = nullptr;
        m_padUpdatedUser = nullptr;
        m_client = nullptr;
        m_lastResult = MTA_SAMODERN_NOT_READY;
    }

    bool IsRegistered() const noexcept { return m_registered; }
    MtaSaModernResult GetLastCallbackResult() const noexcept { return m_lastResult; }

private:
    static void MTA_SAMODERN_CALL OnPadUpdated(
        void* user,
        const MtaSaModernFrameInfo* frame);

    void ProcessPadUpdate(const MtaSaModernFrameInfo* frame);
    void ProcessFrameBegin(const MtaSaModernFrameInfo* frame);

    MtaSaModernGameModuleClient* m_client = nullptr;
    MtaSaModernPadUpdateHandler m_handler = nullptr;
    void* m_user = nullptr;
    MtaSaModernFrameHandler m_frameBeginHandler = nullptr;
    void* m_frameBeginUser = nullptr;
    MtaSaModernFrameHandler m_padUpdatedHandler = nullptr;
    void* m_padUpdatedUser = nullptr;
    MtaSaModernResult m_lastResult = MTA_SAMODERN_NOT_READY;
    bool m_registered = false;
};
