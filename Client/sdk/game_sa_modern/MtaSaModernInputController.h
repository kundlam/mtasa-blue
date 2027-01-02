#pragma once

#include "MtaSaModernControlBindingState.h"
#include "MtaSaModernControlState.h"
#include "MtaSaModernInputBridge.h"
#include "MtaSaModernKeyEventPolicy.h"
#include "MtaSaModernLocalPlayerContext.h"

/*
 * Owns the modern control-state -> player-context -> pad-state pipeline.
 * All methods are game-thread-only, matching the host pad callback contract.
 *
 * The Core/input event layer may feed final logical states through
 * SetControlState, or individual configured binds through BindControl and
 * SetBindingPressed. The latter path aggregates multiple binds with OR
 * semantics and applies per-bind enable state before composition.
 *
 * Destroy only after a successful Unregister().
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

    MtaSaModernResult Register(
        MtaSaModernFrameHandler frameBeginHandler = nullptr,
        void* frameBeginUser = nullptr,
        MtaSaModernFrameHandler padUpdatedHandler = nullptr,
        void* padUpdatedUser = nullptr)
    {
        if (!m_client || !m_client->IsBound())
            return MTA_SAMODERN_NOT_READY;
        return m_bridge.Register(
            &OnPadUpdated, this, frameBeginHandler, frameBeginUser,
            padUpdatedHandler, padUpdatedUser);
    }

    MtaSaModernResult Unregister()
    {
        return m_bridge.Unregister();
    }

    // Only valid after the module reports STOPPED, which guarantees the host
    // has removed the callback and can no longer invoke OnPadUpdated.
    void AbandonAfterHostShutdown() noexcept
    {
        m_bridge.AbandonAfterHostShutdown();
        m_gameplayActive = false;
        ResetControls();
        m_lastContextResult = MTA_SAMODERN_NOT_READY;
    }

    bool IsRegistered() const noexcept { return m_bridge.IsRegistered(); }

    void SetGameplayActive(bool active) noexcept
    {
        m_gameplayActive = active;
        if (!active)
        {
            m_controls.Reset();
            m_bindings.ResetPressedStates();
            m_mouseWheelPending = false;
        }
    }

    // Direct logical-state input, useful for already-aggregated producers.
    bool SetControlState(uint32_t control, bool pressed) noexcept
    {
        return m_controls.Set(control, pressed);
    }

    // Individual configured-bind input. Binding IDs must be stable and unique.
    bool BindControl(uint32_t bindingId, uint32_t control) noexcept
    {
        return m_bindings.Bind(bindingId, control);
    }

    bool UnbindControl(uint32_t bindingId) noexcept
    {
        return m_bindings.Unbind(bindingId);
    }

    bool SetBindingPressed(uint32_t bindingId, bool pressed) noexcept
    {
        return m_bindings.SetPressed(bindingId, pressed);
    }

    bool HandleCursorVisibilityTransition(
        bool wasForcedVisible,
        bool isForcedVisible,
        bool cursorControlsToggled) noexcept
    {
        if (!MtaSaModernKeyEventPolicy::ShouldClearControlsOnCursorTransition(
                wasForcedVisible, isForcedVisible, cursorControlsToggled))
            return false;
        ResetControls();
        return true;
    }

    void NotifyMouseWheelEvent() noexcept
    {
        m_mouseWheelPending = true;
    }

    bool ApplyBindingKeyEvent(
        uint32_t bindingId,
        bool keyDown,
        MtaSaModernKeyEventPolicy::Context context) noexcept
    {
        context.keyDown = keyDown;
        if (context.mouseWheel)
            m_mouseWheelPending = true;
        context.mouseWheel = m_mouseWheelPending;
        uint32_t control = 0;
        if (!m_bindings.GetControl(bindingId, control))
            return false;

        context.zoomControl =
            control == MtaSaModernControlComposer::CONTROL_ZOOM_IN ||
            control == MtaSaModernControlComposer::CONTROL_ZOOM_OUT;
        if (!MtaSaModernKeyEventPolicy::ShouldApplyGtaControlEvent(context))
            return false;

        // CKeyBinds::CallGTAControlBind deliberately ignores
        // RADIO_USER_TRACK_SKIP; preserve that behavior for key events.
        if (control == MtaSaModernControlComposer::CONTROL_RADIO_SKIP)
            return false;

        // Mouse-wheel zoom updates the bind's transient state but is not
        // merged into the pad snapshot, matching the legacy wheel pulse.
        if (context.mouseWheel && context.zoomControl)
            return keyDown ? m_bindings.SetTransientPressed(bindingId)
                           : m_bindings.SetPressed(bindingId, false);

        return m_bindings.SetPressed(bindingId, keyDown);
    }

    bool SetBindingEnabled(uint32_t bindingId, bool enabled) noexcept
    {
        if (!m_bindings.SetEnabled(bindingId, enabled))
            return false;
        if (!enabled)
            m_bindings.SetPressed(bindingId, false);
        return true;
    }

    void SetAllBindingsEnabled(bool enabled) noexcept
    {
        m_bindings.SetAllEnabled(enabled);
        if (!enabled)
            m_bindings.ResetPressedStates();
    }

    bool SetGameplayControlEnabled(uint32_t control, bool enabled) noexcept
    {
        return m_bindings.SetControlEnabled(control, enabled);
    }

    void SetAllGameplayControlsEnabled(bool enabled) noexcept
    {
        m_bindings.SetAllControlsEnabled(enabled);
    }

    void ResetBindingStates() noexcept
    {
        m_bindings.ResetPressedStates();
    }

    void ClearBindings() noexcept
    {
        m_bindings.Clear();
    }

    void ResetControls() noexcept
    {
        m_controls.Reset();
        m_bindings.ResetPressedStates();
        m_mouseWheelPending = false;
    }

    MtaSaModernResult GetLastContextResult() const noexcept
    {
        return m_lastContextResult;
    }

private:
    void ResetControlDomain(bool enteringVehicle) noexcept
    {
        for (uint32_t control = 0;
             control < MtaSaModernControlComposer::CONTROL_COUNT; ++control)
        {
            const bool isBoth =
                control == MtaSaModernControlComposer::CONTROL_ENTER_EXIT ||
                control == MtaSaModernControlComposer::CONTROL_CHANGE_VIEW;
            if (isBoth)
                continue;

            const bool isVehicleControl = control >= 17 && control <= 38;
            const bool isFootControl =
                control <= 8 || (control >= 11 && control <= 16) ||
                (control >= 39 && control <= 43);
            const bool shouldReset = enteringVehicle
                ? isFootControl
                : isVehicleControl;
            if (shouldReset)
            {
                m_controls.Set(control, false);
                m_bindings.ResetControlState(control);
            }
        }
    }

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
        {
            m_bindings.ReleaseTransientBindings();
            m_mouseWheelPending = false;
            return;
        }

        // The global mouse-wheel marker is frame-scoped, not gameplay-scoped.
        // Consume it even while in the menu or while the local player is absent.
        if (!context.gameplayActive || !context.hasLocalPlayer)
        {
            m_bindings.ReleaseTransientBindings();
            m_mouseWheelPending = false;
            return;
        }

        const bool inVehicle =
            (context.entityFlags & MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE) != 0;
        if (inVehicle != m_lastInVehicle)
        {
            // Legacy CKeyBinds releases foot binds on vehicle entry and
            // vehicle binds on exit. CONTROL_BOTH (9/10) is intentionally kept.
            ResetControlDomain(inVehicle);
            m_lastInVehicle = inVehicle;
        }

        bool controls[MtaSaModernControlComposer::CONTROL_COUNT]{};
        m_controls.CopyTo(controls);
        m_bindings.MergeInto(controls);

        MtaSaModernControllerState composed{};
        if (!m_composer.Compose(controls, context, composed))
        {
            m_bindings.ReleaseTransientBindings();
            m_mouseWheelPending = false;
            return;
        }

        padState = composed;
        m_bindings.ReleaseTransientBindings();
        m_mouseWheelPending = false;
    }

    MtaSaModernGameModuleClient* m_client = nullptr;
    MtaSaModernInputBridge m_bridge;
    MtaSaModernControlState m_controls;
    MtaSaModernControlBindingState m_bindings;
    MtaSaModernControlComposer m_composer;
    MtaSaModernResult m_lastContextResult = MTA_SAMODERN_NOT_READY;
    bool m_gameplayActive = false;
    bool m_mouseWheelPending = false;
    bool m_lastInVehicle = false;
};
