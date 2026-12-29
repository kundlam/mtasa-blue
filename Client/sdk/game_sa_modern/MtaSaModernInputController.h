#pragma once

#include "MtaSaModernControlState.h"
#include "MtaSaModernInputBridge.h"
#include "MtaSaModernLocalPlayerContext.h"

/*
 * Owns the modern control-state -> player-context -> pad-state pipeline.
 * All methods are game-thread-only, matching the host pad callback contract.
 *
 * The Core/input event layer feeds final, multi-bind-aggregated logical
 * GTA-control states through SetControlState. It deliberately does not know
 * about CKeyBinds or CGame. Destroy only after a successful Unregister().
 */
class MtaSaModernInputController
{
public:
    explicit MtaSaModernInputController(
        MtaSaModernGameModuleClient* client = nullptr) noexcept
        : m_client(client), m_bridge(client)
    {
    }

    MtaSaModernInputController(const MtaSaModernInputController&) = delete;
    MtaSaModernInputController& operator=(const MtaSaModernInputController&) = delete;
    MtaSaModernInputController(MtaSaModernInputController&&) = delete;
    MtaSaModernInputController& operator=(MtaSaModernInputController&&) = delete;

    MtaSaModernResult Attach(MtaSaModernGameModuleClient* client) noexcept
    {
        if (m_bridge.IsRegistered())
            return MTA_SAMODERN_IN_USE;
        m_client = client;
        return m_bridge.Attach(client);
    }

    MtaSaModernResult Register()
    {
        if (!m_client || !m_client->IsBound())
            return MTA_SAMODERN_NOT_READY;
        return m_bridge.Register(&OnPadUpdated, this);
    }

    MtaSaModernResult Unregister()
    {
        return m_bridge.Unregister();
    }

    bool IsRegistered() const noexcept { return m_bridge.IsRegistered(); }

    void SetGameplayActive(bool active) noexcept
    {
        m_gameplayActive = active;
        if (!active)
            m_controls.Reset();
    }

    bool SetControlState(uint32_t control, bool pressed) noexcept
    {
        return m_controls.Set(control, pressed);
    }

    void ResetControls() noexcept { m_controls.Reset(); }

    MtaSaModernResult GetLastContextResult() const noexcept
    {
        return m_lastContextResult;
    }

private:
    static void OnPadUpdated(
        void* user,
        MtaSaModernControllerState* state,
        const MtaSaModernFrameInfo* frame)
    {
        (void)frame;
        auto* controller = static_cast<MtaSaModernInputController*>(user);
        if (controller && state)
            controller->Compose(*state);
    }

    void Compose(MtaSaModernControllerState& padState)
    {
        MtaSaModernControlComposer::Context context{};
        m_lastContextResult = MtaSaModernLocalPlayerContext::Read(
            *m_client, m_gameplayActive, context);
        if (m_lastContextResult != MTA_SAMODERN_OK)
            return;

        bool controls[MtaSaModernControlComposer::CONTROL_COUNT]{};
        m_controls.CopyTo(controls);

        MtaSaModernControllerState composed{};
        if (!m_composer.Compose(controls, context, composed))
            return;

        padState = composed;
    }

    MtaSaModernGameModuleClient* m_client = nullptr;
    MtaSaModernInputBridge m_bridge;
    MtaSaModernControlState m_controls;
    MtaSaModernControlComposer m_composer;
    MtaSaModernResult m_lastContextResult = MTA_SAMODERN_NOT_READY;
    bool m_gameplayActive = false;
};
