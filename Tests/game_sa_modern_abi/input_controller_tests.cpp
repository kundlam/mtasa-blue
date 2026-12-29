#include "MtaSaModernInputController.h"

#include <cstring>

namespace
{
MtaSaModernControllerState g_current{};
MtaSaModernControllerState g_previous{};
MtaSaModernCallbacks g_callbacks{};
void* g_callbackUser = nullptr;
uint32_t g_playerFlags = 0;
bool g_playerExists = true;
bool g_horn = false;

int32_t MTA_SAMODERN_GAME_MODULE_CALL Start(uint32_t*) { return MTA_SAMODERN_OK; }
int32_t MTA_SAMODERN_GAME_MODULE_CALL Stop() { return MTA_SAMODERN_OK; }
uint32_t MTA_SAMODERN_GAME_MODULE_CALL GetState() { return 1; }
int32_t MTA_SAMODERN_GAME_MODULE_CALL SetPaused(int32_t) { return MTA_SAMODERN_OK; }
int32_t MTA_SAMODERN_GAME_MODULE_CALL GetRuntimeState(uint32_t* state)
{
    if (!state) return MTA_SAMODERN_INVALID_ARGUMENT;
    *state = MTA_SAMODERN_STATE_RUNNING;
    return MTA_SAMODERN_OK;
}
int32_t MTA_SAMODERN_GAME_MODULE_CALL GetFrameInfo(MtaSaModernFrameInfo* frame)
{
    if (!frame) return MTA_SAMODERN_INVALID_ARGUMENT;
    *frame = {};
    frame->struct_size = sizeof(*frame);
    return MTA_SAMODERN_OK;
}
int32_t MTA_SAMODERN_GAME_MODULE_CALL GetPlayer(MtaSaModernEntityHandle* player)
{
    if (!player) return MTA_SAMODERN_INVALID_ARGUMENT;
    *player = g_playerExists ? 1 : MTA_SAMODERN_INVALID_ENTITY;
    return MTA_SAMODERN_OK;
}
int32_t MTA_SAMODERN_GAME_MODULE_CALL GetEntityState(
    MtaSaModernEntityHandle player, MtaSaModernEntityState* state)
{
    if (!state || player != 1) return MTA_SAMODERN_INVALID_ARGUMENT;
    const uint32_t size = state->struct_size;
    *state = {};
    state->struct_size = size;
    state->kind = MTA_SAMODERN_ENTITY_PED;
    state->flags = g_playerFlags;
    return MTA_SAMODERN_OK;
}
int32_t MTA_SAMODERN_GAME_MODULE_CALL GetPad(MtaSaModernControllerState* state)
{
    if (!state) return MTA_SAMODERN_INVALID_ARGUMENT;
    *state = g_current;
    return MTA_SAMODERN_OK;
}
int32_t MTA_SAMODERN_GAME_MODULE_CALL SetPad(const MtaSaModernControllerState* state)
{
    if (!state) return MTA_SAMODERN_INVALID_ARGUMENT;
    g_current = *state;
    return MTA_SAMODERN_OK;
}
int32_t MTA_SAMODERN_GAME_MODULE_CALL SetPrevious(const MtaSaModernControllerState* state)
{
    if (!state) return MTA_SAMODERN_INVALID_ARGUMENT;
    g_previous = *state;
    return MTA_SAMODERN_OK;
}
int32_t MTA_SAMODERN_GAME_MODULE_CALL SetHorn(int32_t active)
{
    if (active != 0 && active != 1) return MTA_SAMODERN_INVALID_ARGUMENT;
    g_horn = active != 0;
    return MTA_SAMODERN_OK;
}
int32_t MTA_SAMODERN_GAME_MODULE_CALL SetCallbacks(
    const MtaSaModernCallbacks* callbacks, void* user)
{
    if (!callbacks || callbacks->struct_size < sizeof(MtaSaModernCallbacks))
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_callbacks = *callbacks;
    g_callbackUser = user;
    return MTA_SAMODERN_OK;
}

void Tick(uint64_t frameNumber)
{
    MtaSaModernFrameInfo frame{};
    frame.struct_size = sizeof(frame);
    frame.frame_number = frameNumber;
    if (g_callbacks.on_pad_updated)
        g_callbacks.on_pad_updated(g_callbackUser, &frame);
}
}

int main()
{
    constexpr uint64_t capabilities =
        MTA_SAMODERN_CAP_LIFECYCLE |
        MTA_SAMODERN_CAP_FRAME_CALLBACKS |
        MTA_SAMODERN_CAP_LOCAL_PLAYER |
        MTA_SAMODERN_CAP_LOCAL_PAD_INPUT |
        MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK;

    MtaSaModernGameModuleApi api{};
    api.struct_size = sizeof(api);
    api.abi_version = MTA_SAMODERN_GAME_MODULE_ABI_VERSION;
    api.capabilities = capabilities;
    api.start = &Start;
    api.stop = &Stop;
    api.get_state = &GetState;
    api.set_paused = &SetPaused;
    api.get_frame_info = &GetFrameInfo;
    api.get_local_player = &GetPlayer;
    api.get_entity_state = &GetEntityState;
    api.get_runtime_state = &GetRuntimeState;
    api.get_local_pad_state = &GetPad;
    api.set_local_pad_state = &SetPad;
    api.set_local_pad_previous_state = &SetPrevious;
    api.set_local_pad_horn_state = &SetHorn;
    api.set_callbacks = &SetCallbacks;

    MtaSaModernGameModuleClient client;
    MtaSaModernGameModuleApiError error{};
    if (!client.BindApi(&api, capabilities, &error))
        return 1;

    MtaSaModernInputController controller(&client);
    if (controller.Register() != MTA_SAMODERN_OK)
        return 2;
    if (controller.SetControlState(MtaSaModernControlComposer::CONTROL_COUNT, true))
        return 3;
    controller.SetGameplayActive(true);
    if (!controller.BindControl(100, MtaSaModernControlComposer::CONTROL_FORWARD) ||
        !controller.BindControl(101, MtaSaModernControlComposer::CONTROL_FORWARD) ||
        !controller.BindControl(102, MtaSaModernControlComposer::CONTROL_FIRE) ||
        !controller.BindControl(105, MtaSaModernControlComposer::CONTROL_BACKWARD) ||
        !controller.BindControl(106, MtaSaModernControlComposer::CONTROL_ZOOM_IN) ||
        !controller.BindControl(107, MtaSaModernControlComposer::CONTROL_RADIO_SKIP) ||
        !controller.SetBindingPressed(100, true) ||
        !controller.SetBindingPressed(102, true))
        return 4;

    MtaSaModernKeyEventPolicy::Context keyPolicy{};
    keyPolicy.guiInputVisible = true;
    if (controller.ApplyBindingKeyEvent(106, true, keyPolicy))
        return 22;
    keyPolicy.ignoredByGui = true;
    if (!controller.ApplyBindingKeyEvent(105, true, keyPolicy))
        return 23;
    // Key-up is allowed through GUI focus to avoid stuck controls.
    keyPolicy.ignoredByGui = false;
    if (!controller.ApplyBindingKeyEvent(105, false, keyPolicy))
        return 25;

    keyPolicy = {};
    if (controller.ApplyBindingKeyEvent(107, true, keyPolicy) ||
        controller.ApplyBindingKeyEvent(107, false, keyPolicy))
        return 32;

    keyPolicy = {};
    keyPolicy.mouseWheel = true;
    keyPolicy.zoomControl = true;
    if (controller.ApplyBindingKeyEvent(106, true, keyPolicy))
        return 26;

    g_current = {};
    g_current.right_stick_x = 19;
    Tick(1);
    if (g_previous.right_stick_x != 19 ||
        g_current.left_stick_y != -128 || g_current.button_circle != 255)
        return 5;

    // Releasing one of two binds mapped to forward keeps the control active.
    if (!controller.SetBindingPressed(101, true) ||
        !controller.SetBindingPressed(100, false))
        return 14;
    Tick(1);
    if (g_current.left_stick_y != -128)
        return 15;
    if (!controller.SetBindingPressed(101, false))
        return 16;
    Tick(1);
    if (g_current.left_stick_y != 0)
        return 17;
    if (controller.GetLastContextResult() != MTA_SAMODERN_OK)
        return 6;

    // Entering forced cursor mode with gameplay cursor controls enabled clears
    // held gameplay controls exactly once.
    if (!controller.HandleCursorVisibilityTransition(false, true, true))
        return 27;
    Tick(1);
    if (g_current.left_stick_y != 0 || g_current.button_circle != 0)
        return 28;
    if (controller.HandleCursorVisibilityTransition(true, true, true) ||
        controller.HandleCursorVisibilityTransition(false, true, false))
        return 29;
    if (!controller.SetBindingPressed(100, true) ||
        !controller.SetBindingPressed(102, true))
        return 30;
    Tick(1);
    if (g_current.left_stick_y != -128 || g_current.button_circle != 255)
        return 31;

    // Control-level disable suppresses the aggregate without losing bind state.
    if (!controller.SetGameplayControlEnabled(MtaSaModernControlComposer::CONTROL_FORWARD, false))
        return 18;
    Tick(1);
    if (g_current.left_stick_y != 0)
        return 19;
    if (!controller.SetGameplayControlEnabled(MtaSaModernControlComposer::CONTROL_FORWARD, true))
        return 20;
    Tick(1);
    if (g_current.left_stick_y != -128)
        return 21;

    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_DETONATOR_EQUIPPED;
    Tick(2);
    if (g_current.button_circle != 0)
        return 7;

    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_DEAD;
    Tick(3);
    MtaSaModernControllerState zero{};
    if (std::memcmp(&g_current, &zero, sizeof(zero)) != 0)
        return 8;

    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE;
    controller.ResetControls();
    if (!controller.BindControl(103, MtaSaModernControlComposer::CONTROL_ACCELERATE) ||
        !controller.BindControl(104, MtaSaModernControlComposer::CONTROL_HORN) ||
        !controller.SetBindingPressed(103, true) ||
        !controller.SetBindingPressed(104, true))
        return 9;
    Tick(4);
    if (g_current.button_cross != 255 || g_current.shock_button_l != 255 || !g_horn)
        return 10;

    // Outside gameplay the host's own sampled state is preserved untouched.
    controller.SetGameplayActive(false);
    g_current = {};
    g_current.left_stick_x = 91;
    Tick(5);
    if (g_current.left_stick_x != 91)
        return 11;

    // Missing local player also leaves the host state untouched.
    controller.SetGameplayActive(true);
    g_playerExists = false;
    g_current = {};
    g_current.right_stick_y = -73;
    Tick(6);
    if (g_current.right_stick_y != -73)
        return 12;

    if (controller.Unregister() != MTA_SAMODERN_OK || controller.IsRegistered())
        return 13;
    return 0;
}
