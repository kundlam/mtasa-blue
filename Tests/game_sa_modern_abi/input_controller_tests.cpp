#include "MtaSaModernCoreKeyBindAdapter.h"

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
int g_bindIdentities[256]{};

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
    MtaSaModernCoreKeyBindAdapter router(&controller);
    if (!router.RegisterBind(&g_bindIdentities[100], 0x57, MtaSaModernControlComposer::CONTROL_FORWARD) ||
        !router.RegisterBind(&g_bindIdentities[101], 0x26, MtaSaModernControlComposer::CONTROL_FORWARD) ||
        !router.RegisterBind(&g_bindIdentities[102], 0x01, MtaSaModernControlComposer::CONTROL_FIRE) ||
        !router.RegisterBind(&g_bindIdentities[105], 0x53, MtaSaModernControlComposer::CONTROL_BACKWARD, true) ||
        !router.RegisterBind(&g_bindIdentities[106], 0x78, MtaSaModernControlComposer::CONTROL_ZOOM_IN) ||
        !router.RegisterBind(&g_bindIdentities[107], 0x51, MtaSaModernControlComposer::CONTROL_RADIO_SKIP) ||
        !router.RegisterBind(&g_bindIdentities[108], 0x61, MtaSaModernControlComposer::CONTROL_AIM) ||
        !router.RegisterBind(&g_bindIdentities[110], 0x01, MtaSaModernControlComposer::CONTROL_ACTION) ||
        !router.RegisterBind(&g_bindIdentities[112], 0x79, MtaSaModernControlComposer::CONTROL_ZOOM_OUT) ||
        !router.RegisterBind(&g_bindIdentities[113], 0x45, MtaSaModernControlComposer::CONTROL_ENTER_EXIT) ||
        router.GetBindingCount() != 10)
        return 4;

    // Bulk Core control-state changes bypass individual key bindings. Verify
    // that the adapter forwards those direct logical states into the composer.
    if (!router.SetControlState(MtaSaModernControlComposer::CONTROL_FORWARD, true))
        return 61;
    Tick(0);
    if (g_current.left_stick_y != -128)
        return 62;
    if (!router.SetControlState(MtaSaModernControlComposer::CONTROL_FORWARD, false))
        return 63;
    Tick(0);
    if (g_current.left_stick_y != 0)
        return 64;

    uint32_t stableBindingId = 0;
    uint32_t secondBindingId = 0;
    if (!router.GetBindingId(&g_bindIdentities[100], stableBindingId) ||
        stableBindingId == 0 ||
        !router.GetBindingId(&g_bindIdentities[101], secondBindingId) ||
        secondBindingId == 0 || secondBindingId == stableBindingId ||
        !router.RegisterBind(&g_bindIdentities[100], 0x57,
                            MtaSaModernControlComposer::CONTROL_FORWARD) ||
        router.RegisterBind(&g_bindIdentities[100], 0x26,
                            MtaSaModernControlComposer::CONTROL_FORWARD))
        return 55;

    // A physical key's GUI-ignore policy belongs to the key, not individual binds.
    if (router.RegisterBind(&g_bindIdentities[109], 0x78, MtaSaModernControlComposer::CONTROL_FIRE, true))
        return 33;
    std::size_t processedForMouse1 = 0;
    if (!router.ProcessKeyEvent(0x57, true, MtaSaModernKeyEventPolicy::Context{}) ||
        !router.ProcessKeyEvent(0x01, true, MtaSaModernKeyEventPolicy::Context{},
                                &processedForMouse1) ||
        processedForMouse1 != 2)
        return 34;

    MtaSaModernKeyEventPolicy::Context keyPolicy{};
    keyPolicy.guiInputVisible = true;
    if (router.ProcessKeyEvent(0x78, true, keyPolicy))
        return 22;
    if (!router.ProcessKeyEvent(0x53, true, keyPolicy))
        return 23;
    // Key-up is allowed through GUI focus to avoid stuck controls.
    if (!router.ProcessKeyEvent(0x53, false, keyPolicy))
        return 25;

    keyPolicy = {};
    if (router.ProcessKeyEvent(0x51, true, keyPolicy) ||
        router.ProcessKeyEvent(0x51, false, keyPolicy))
        return 32;

    // Hold aim to exercise zoom's actual pad mapping.
    if (!router.ProcessKeyEvent(0x61, true, MtaSaModernKeyEventPolicy::Context{}))
        return 35;

    // Mouse-wheel zoom updates binding state, but contributes for no pad frame.
    keyPolicy = {};
    keyPolicy.mouseWheel = true;
    if (router.ProcessKeyEvent(0x77, true, keyPolicy))
        return 26; // unbound wheel event still starts the frame's wheel pulse
    if (!router.ProcessKeyEvent(0x78, true, MtaSaModernKeyEventPolicy::Context{}) ||
        !router.ProcessKeyEvent(0x79, true, MtaSaModernKeyEventPolicy::Context{}))
        return 50;

    g_current = {};
    g_current.right_stick_x = 19;
    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_AIMING_GUN;
    Tick(1);
    if (g_previous.right_stick_x != 19 ||
        g_current.left_stick_y != -128 || g_current.button_circle != 255 ||
        g_current.left_shoulder2 != 0 || g_current.right_shoulder2 != 0)
        return 5;
    Tick(2);
    if (g_current.left_shoulder2 != 0 || g_current.right_shoulder2 != 0)
        return 36;

    // A normal key-bound zoom remains held until its key-up transition.
    if (!router.ProcessKeyEvent(0x78, true, MtaSaModernKeyEventPolicy::Context{}))
        return 37;
    Tick(3);
    if (g_current.left_shoulder2 != 255)
        return 38;
    if (!router.ProcessKeyEvent(0x78, false, MtaSaModernKeyEventPolicy::Context{}))
        return 39;
    Tick(4);
    if (g_current.left_shoulder2 != 0)
        return 40;
    if (!router.ProcessKeyEvent(0x61, false, MtaSaModernKeyEventPolicy::Context{}))
        return 41;
    g_playerFlags = 0;

    // Releasing one of two binds mapped to forward keeps the control active.
    if (!router.ProcessKeyEvent(0x26, true, MtaSaModernKeyEventPolicy::Context{}) ||
        !router.ProcessKeyEvent(0x57, false, MtaSaModernKeyEventPolicy::Context{}))
        return 14;
    Tick(1);
    if (g_current.left_stick_y != -128)
        return 15;
    if (!router.ProcessKeyEvent(0x26, false, MtaSaModernKeyEventPolicy::Context{}))
        return 16;
    Tick(1);
    if (g_current.left_stick_y != 0)
        return 17;
    if (controller.GetLastContextResult() != MTA_SAMODERN_OK)
        return 6;

    // Focus loss releases all tracked gameplay binds without deleting config.
    if (!router.ProcessKeyEvent(0x57, true, MtaSaModernKeyEventPolicy::Context{}))
        return 42;
    router.OnLoseFocus();
    Tick(5);
    if (g_current.left_stick_y != 0 || router.GetBindingCount() != 10)
        return 43;

    // One key may drive several GTA controls; deactivating a bind clears its
    // held state so reactivation cannot resurrect an old key-down.
    if (!router.RegisterBind(&g_bindIdentities[111], 0x44,
                                MtaSaModernControlComposer::CONTROL_CONVERSATION_YES) ||
        !router.SetBindActive(&g_bindIdentities[111], false) ||
        router.ProcessKeyEvent(0x44, true, MtaSaModernKeyEventPolicy::Context{}) ||
        !router.SetBindActive(&g_bindIdentities[111], true))
        return 44;
    Tick(6);
    if (g_current.dpad_right != 0)
        return 45;
    if (!router.ProcessKeyEvent(0x44, true, MtaSaModernKeyEventPolicy::Context{}))
        return 46;
    Tick(7);
    if (g_current.dpad_right != 255)
        return 47;
    if (!router.SetBindActive(&g_bindIdentities[111], false))
        return 48;
    Tick(8);
    if (g_current.dpad_right != 0 ||
        !router.UnregisterBind(&g_bindIdentities[111]) || router.GetBindingCount() != 10)
        return 49;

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
    if (!router.ProcessKeyEvent(0x57, true, MtaSaModernKeyEventPolicy::Context{}) ||
        !router.ProcessKeyEvent(0x01, true, MtaSaModernKeyEventPolicy::Context{}))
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

    // CONTROL_BOTH (enter/exit) survives the foot/vehicle bind reset.
    if (!router.ProcessKeyEvent(0x45, true, MtaSaModernKeyEventPolicy::Context{}))
        return 51;
    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE;
    Tick(2);
    if (g_current.left_stick_y != 0 || g_current.button_circle != 0 ||
        g_current.button_triangle != 255)
        return 52;
    g_playerFlags = 0;
    Tick(3);
    if (g_current.left_stick_y != 0 || g_current.button_triangle != 255)
        return 53;
    if (!router.ProcessKeyEvent(0x45, false, MtaSaModernKeyEventPolicy::Context{}) ||
        !router.ProcessKeyEvent(0x57, true, MtaSaModernKeyEventPolicy::Context{}) ||
        !router.ProcessKeyEvent(0x01, true, MtaSaModernKeyEventPolicy::Context{}))
        return 54;

    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_DETONATOR_EQUIPPED;
    Tick(4);
    if (g_current.button_circle != 0)
        return 7;

    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_DEAD;
    Tick(3);
    MtaSaModernControllerState zero{};
    if (std::memcmp(&g_current, &zero, sizeof(zero)) != 0)
        return 8;

    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE;
    controller.ResetControls();
    if (!router.RegisterBind(&g_bindIdentities[103], 0x41, MtaSaModernControlComposer::CONTROL_ACCELERATE) ||
        !router.RegisterBind(&g_bindIdentities[104], 0x42, MtaSaModernControlComposer::CONTROL_HORN) ||
        !router.ProcessKeyEvent(0x41, true, MtaSaModernKeyEventPolicy::Context{}) ||
        !router.ProcessKeyEvent(0x42, true, MtaSaModernKeyEventPolicy::Context{}))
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

    // A wheel event outside gameplay is consumed by the next pad callback and
    // must not suppress a normal zoom key after gameplay resumes.
    controller.SetGameplayActive(false);
    MtaSaModernKeyEventPolicy::Context wheelWhileInactive{};
    wheelWhileInactive.mouseWheel = true;
    if (router.ProcessKeyEvent(0x77, true, wheelWhileInactive))
        return 56;
    Tick(7);

    g_playerExists = true;
    g_playerFlags = MTA_SAMODERN_ENTITY_FLAG_AIMING_GUN;
    controller.SetGameplayActive(true);
    if (!router.ProcessKeyEvent(0x78, true, MtaSaModernKeyEventPolicy::Context{}))
        return 57;
    Tick(8);
    if (g_current.left_shoulder2 != 255)
        return 58;
    if (!router.ProcessKeyEvent(0x78, false, MtaSaModernKeyEventPolicy::Context{}))
        return 59;
    Tick(9);
    if (g_current.left_shoulder2 != 0)
        return 60;

    router.Clear();
    if (controller.Unregister() != MTA_SAMODERN_OK || controller.IsRegistered())
        return 13;
    return 0;
}
