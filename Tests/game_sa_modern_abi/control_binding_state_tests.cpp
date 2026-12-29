#include "MtaSaModernControlBindingState.h"

int main()
{
    MtaSaModernControlBindingState bindings;
    constexpr uint32_t FORWARD = MtaSaModernControlComposer::CONTROL_FORWARD;
    constexpr uint32_t FIRE = MtaSaModernControlComposer::CONTROL_FIRE;

    bool pressed = false;
    if (!bindings.Bind(10, FORWARD) || !bindings.Bind(11, FORWARD) ||
        !bindings.Bind(12, FIRE) || bindings.GetBindingCount() != 3)
        return 1;

    // Duplicate IDs are idempotent only when they retain the same control.
    if (!bindings.Bind(10, FORWARD) || bindings.Bind(10, FIRE))
        return 2;

    if (!bindings.SetPressed(10, true) ||
        !bindings.GetControlState(FORWARD, pressed) || !pressed)
        return 3;

    // Releasing one of two binds must not release the shared logical control.
    if (!bindings.SetPressed(11, true) || !bindings.SetPressed(10, false) ||
        !bindings.GetControlState(FORWARD, pressed) || !pressed)
        return 4;

    if (!bindings.SetPressed(11, false) ||
        !bindings.GetControlState(FORWARD, pressed) || pressed)
        return 5;

    if (!bindings.SetPressed(10, true) || !bindings.SetEnabled(10, false) ||
        !bindings.GetControlState(FORWARD, pressed) || pressed)
        return 6;

    // Disabled bindings preserve their physical state but do not contribute.
    if (!bindings.SetEnabled(10, true) ||
        !bindings.GetControlState(FORWARD, pressed) || !pressed)
        return 7;

    // Control-level enable state mirrors CKeyBinds' SBindableGTAControl flag.
    if (!bindings.SetControlEnabled(FORWARD, false) ||
        !bindings.GetControlState(FORWARD, pressed) || pressed)
        return 16;
    bool directControls[MtaSaModernControlComposer::CONTROL_COUNT]{};
    directControls[FORWARD] = true;
    bindings.MergeInto(directControls);
    if (directControls[FORWARD])
        return 18;
    if (!bindings.SetControlEnabled(FORWARD, true) ||
        !bindings.GetControlState(FORWARD, pressed) || !pressed)
        return 17;

    if (!bindings.SetPressed(12, true) || !bindings.SetPressed(10, false))
        return 8;

    // Transient wheel-style presses are tracked but omitted from composition.
    if (!bindings.SetTransientPressed(11) ||
        !bindings.GetControlState(FORWARD, pressed) || pressed)
        return 19;
    bool transientControls[MtaSaModernControlComposer::CONTROL_COUNT]{};
    bindings.MergeInto(transientControls);
    if (transientControls[FORWARD])
        return 20;
    bindings.ReleaseTransientBindings();
    if (!bindings.GetControlState(FORWARD, pressed) || pressed)
        return 21;
    if (!bindings.SetPressed(10, true))
        return 22;
    bindings.SetAllEnabled(false);
    bool controls[MtaSaModernControlComposer::CONTROL_COUNT]{};
    bindings.MergeInto(controls);
    if (controls[FORWARD] || controls[FIRE])
        return 9;

    bindings.SetAllEnabled(true);
    bindings.MergeInto(controls);
    if (!controls[FORWARD] || !controls[FIRE])
        return 10;

    bindings.ResetPressedStates();
    if (!bindings.GetControlState(FORWARD, pressed) || pressed ||
        !bindings.GetControlState(FIRE, pressed) || pressed)
        return 11;

    if (!bindings.SetPressed(10, true) || !bindings.Unbind(10) ||
        bindings.Unbind(10) || bindings.GetBindingCount() != 2)
        return 12;

    if (!bindings.GetControlState(FORWARD, pressed) || pressed)
        return 13;

    if (!bindings.SetControlEnabled(FIRE, false) ||
        bindings.SetControlEnabled(MtaSaModernControlComposer::CONTROL_COUNT, true) ||
        bindings.Bind(MtaSaModernControlBindingState::INVALID_BINDING, FORWARD) ||
        bindings.Bind(99, MtaSaModernControlComposer::CONTROL_COUNT) ||
        bindings.SetPressed(99, true) ||
        bindings.GetControlState(MtaSaModernControlComposer::CONTROL_COUNT, pressed))
        return 14;

    bindings.Clear();
    if (bindings.GetBindingCount() != 0 ||
        bindings.SetPressed(11, true) ||
        bindings.GetControlState(FORWARD, pressed) == false)
        return 15;

    return 0;
}
