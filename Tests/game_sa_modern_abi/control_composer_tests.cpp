#include "MtaSaModernControlState.h"
#include "MtaSaModernLocalPlayerContext.h"

#include <cstring>

int main()
{
    MtaSaModernControlState logicalControls;
    bool snapshot[MtaSaModernControlComposer::CONTROL_COUNT]{};
    bool pressed = false;
    if (logicalControls.Set(MtaSaModernControlComposer::CONTROL_FORWARD, true) == false ||
        logicalControls.Get(MtaSaModernControlComposer::CONTROL_FORWARD, pressed) == false || !pressed)
        return 13;
    if (logicalControls.Set(MtaSaModernControlComposer::CONTROL_COUNT, true))
        return 14;
    logicalControls.CopyTo(snapshot);
    if (!snapshot[MtaSaModernControlComposer::CONTROL_FORWARD])
        return 15;
    logicalControls.Reset();
    logicalControls.CopyTo(snapshot);
    if (snapshot[MtaSaModernControlComposer::CONTROL_FORWARD])
        return 16;

    MtaSaModernControlComposer composer;
    bool controls[MtaSaModernControlComposer::CONTROL_COUNT]{};
    MtaSaModernControlComposer::Context context{};
    MtaSaModernControllerState state{};

    state.left_stick_x = 77;
    if (composer.Compose(controls, context, state) || state.left_stick_x != 77)
        return 1;

    context.gameplayActive = true;
    if (composer.Compose(controls, context, state) || state.left_stick_x != 77)
        return 2;

    context.hasLocalPlayer = true;
    controls[MtaSaModernControlComposer::CONTROL_FORWARD] = true;
    controls[MtaSaModernControlComposer::CONTROL_LEFT] = true;
    controls[MtaSaModernControlComposer::CONTROL_FIRE] = true;
    controls[MtaSaModernControlComposer::CONTROL_JUMP] = true;
    if (!composer.Compose(controls, context, state))
        return 3;
    if (state.left_stick_y != -128 || state.left_stick_x != -128 ||
        state.button_circle != 255 || state.button_square != 255)
        return 4;

    context.entityFlags = MTA_SAMODERN_ENTITY_FLAG_DEAD;
    if (!composer.Compose(controls, context, state))
        return 5;
    MtaSaModernControllerState zero{};
    if (std::memcmp(&state, &zero, sizeof(state)) != 0)
        return 6;

    context.entityFlags = MTA_SAMODERN_ENTITY_FLAG_DETONATOR_EQUIPPED;
    if (!composer.Compose(controls, context, state) || state.button_circle != 0)
        return 7;

    context.entityFlags = MTA_SAMODERN_ENTITY_FLAG_AIMING_GUN;
    controls[MtaSaModernControlComposer::CONTROL_AIM] = true;
    controls[MtaSaModernControlComposer::CONTROL_ZOOM_IN] = true;
    controls[MtaSaModernControlComposer::CONTROL_NEXT_WEAPON] = true;
    controls[MtaSaModernControlComposer::CONTROL_JUMP] = true;
    if (!composer.Compose(controls, context, state) ||
        state.left_shoulder2 != 255 || state.right_shoulder2 != 0 ||
        state.button_square != 0)
        return 8;

    controls[MtaSaModernControlComposer::CONTROL_FORWARD] = false;
    controls[MtaSaModernControlComposer::CONTROL_BACKWARD] = true;
    controls[MtaSaModernControlComposer::CONTROL_LEFT] = false;
    controls[MtaSaModernControlComposer::CONTROL_RIGHT] = true;
    context.entityFlags = 0;
    if (!composer.Compose(controls, context, state))
        return 9;
    controls[MtaSaModernControlComposer::CONTROL_FORWARD] = true;
    controls[MtaSaModernControlComposer::CONTROL_BACKWARD] = true;
    controls[MtaSaModernControlComposer::CONTROL_LEFT] = true;
    controls[MtaSaModernControlComposer::CONTROL_RIGHT] = true;
    if (!composer.Compose(controls, context, state) ||
        state.left_stick_y != 128 || state.left_stick_x != 128)
        return 10;

    context.entityFlags = MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE |
                          MTA_SAMODERN_ENTITY_FLAG_ENTERING_VEHICLE;
    controls[MtaSaModernControlComposer::CONTROL_ACCELERATE] = true;
    controls[MtaSaModernControlComposer::CONTROL_REVERSE] = true;
    controls[MtaSaModernControlComposer::CONTROL_HORN] = true;
    controls[MtaSaModernControlComposer::CONTROL_LOOK_BEHIND_BOTH] = true;
    if (!composer.Compose(controls, context, state) ||
        state.button_cross != 255 || state.button_square != 255 ||
        state.shock_button_l != 255 || state.left_shoulder2 != 255 ||
        state.right_shoulder2 != 255 || state.left_stick_y != 0)
        return 11;

    // g_bcControls[35..38] are SPECIAL_CONTROL_LEFT/RIGHT/DOWN/UP.
    // The legacy pad path maps these four controls to the right-stick axes.
    context.entityFlags = MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE;
    controls[MtaSaModernControlComposer::CONTROL_SPECIAL_LEFT] = true;
    controls[MtaSaModernControlComposer::CONTROL_SPECIAL_UP] = true;
    if (!composer.Compose(controls, context, state) ||
        state.right_stick_x != 128 || state.right_stick_y != 128)
        return 18;
    controls[MtaSaModernControlComposer::CONTROL_SPECIAL_LEFT] = false;
    controls[MtaSaModernControlComposer::CONTROL_SPECIAL_UP] = false;

    context.entityFlags = 0;
    controls[MtaSaModernControlComposer::CONTROL_FORWARD] = false;
    controls[MtaSaModernControlComposer::CONTROL_BACKWARD] = false;
    controls[MtaSaModernControlComposer::CONTROL_LEFT] = false;
    controls[MtaSaModernControlComposer::CONTROL_RIGHT] = false;
    if (!composer.Compose(controls, context, state) ||
        state.left_stick_y != 0 || state.left_stick_x != 0)
        return 12;

    return 0;
}
