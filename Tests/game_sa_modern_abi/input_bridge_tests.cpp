#include "MtaSaModernInputBridge.h"

#include <cstring>

namespace
{
MtaSaModernControllerState g_current{};
MtaSaModernControllerState g_previous{};
MtaSaModernCallbacks g_callbacks{};
void* g_callbackUser = nullptr;
bool g_horn = false;
int g_handlerCalls = 0;
int g_userToken = 0;
bool g_receivedExpectedFrame = false;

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

void OnPad(void* user, CControllerState* state, const MtaSaModernFrameInfo* frame)
{
    ++g_handlerCalls;
    g_receivedExpectedFrame = user == &g_userToken && frame &&
        frame->frame_number == 77;
    state->LeftStickX = 111;
    state->ShockButtonL = 255;
}
}

int main()
{
    constexpr uint64_t required =
        MTA_SAMODERN_CAP_LIFECYCLE |
        MTA_SAMODERN_CAP_FRAME_CALLBACKS |
        MTA_SAMODERN_CAP_LOCAL_PAD_INPUT |
        MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK;

    MtaSaModernGameModuleClient client;
    MtaSaModernInputBridge bridge;
    if (bridge.Register(&OnPad, &g_userToken) != MTA_SAMODERN_NOT_READY)
        return 1;
    if (bridge.Register(nullptr, nullptr) != MTA_SAMODERN_NOT_READY)
        return 2;

    MtaSaModernGameModuleApi api{};
    api.struct_size = sizeof(api);
    api.abi_version = MTA_SAMODERN_GAME_MODULE_ABI_VERSION;
    api.capabilities = required;
    api.start = &Start;
    api.stop = &Stop;
    api.get_state = &GetState;
    api.set_paused = &SetPaused;
    api.get_runtime_state = &GetRuntimeState;
    api.get_frame_info = &GetFrameInfo;
    api.get_local_pad_state = &GetPad;
    api.set_local_pad_state = &SetPad;
    api.set_local_pad_previous_state = &SetPrevious;
    api.set_local_pad_horn_state = &SetHorn;
    api.set_callbacks = &SetCallbacks;

    MtaSaModernGameModuleApiError error{};
    if (!client.BindApi(&api, required, &error))
        return 3;
    if (bridge.Attach(&client) != MTA_SAMODERN_OK)
        return 4;
    if (bridge.Register(nullptr, nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 5;
    if (bridge.Register(&OnPad, &g_userToken) != MTA_SAMODERN_OK)
        return 6;
    if (!bridge.IsRegistered() || !g_callbacks.on_pad_updated || g_callbackUser != &bridge)
        return 7;

    g_current = {};
    g_current.left_stick_x = -42;
    g_current.shock_button_l = 0;
    MtaSaModernFrameInfo frame{};
    frame.struct_size = sizeof(frame);
    frame.frame_number = 77;
    g_callbacks.on_pad_updated(g_callbackUser, &frame);

    if (g_handlerCalls != 1 || !g_receivedExpectedFrame)
        return 8;
    if (g_previous.left_stick_x != -42 || g_previous.shock_button_l != 0)
        return 9;
    if (g_current.left_stick_x != 111 || g_current.shock_button_l != 255 || !g_horn)
        return 10;
    if (bridge.GetLastCallbackResult() != MTA_SAMODERN_OK)
        return 11;

    if (bridge.Unregister() != MTA_SAMODERN_OK)
        return 12;
    if (bridge.IsRegistered() || g_callbacks.on_pad_updated || g_callbackUser != nullptr)
        return 13;
    if (bridge.Unregister() != MTA_SAMODERN_OK)
        return 14;

    return 0;
}
