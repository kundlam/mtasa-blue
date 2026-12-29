#include "MtaSaModernGameModuleClient.h"

#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#endif

namespace
{
int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeStart(uint32_t* errorOut)
{
    if (errorOut)
        *errorOut = 42u;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeStop()
{
    return MTA_SAMODERN_OK;
}

uint32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetState()
{
    return 3u;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetRuntimeState(uint32_t* stateOut)
{
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *stateOut = MTA_SAMODERN_STATE_RUNNING;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeSetPaused(int32_t paused)
{
    return paused == 0 || paused == 1 ? MTA_SAMODERN_OK : MTA_SAMODERN_INVALID_ARGUMENT;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetFrameInfo(MtaSaModernFrameInfo* frameOut)
{
    if (!frameOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    frameOut->frame_number = 123u;
    frameOut->delta_seconds = 0.016;
    return MTA_SAMODERN_OK;
}
}

int main()
{
    constexpr uint64_t required =
        MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS;

    MtaSaModernGameModuleClient client;
    MtaSaModernGameModuleApiError error = MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE;
    if (client.BindApi(nullptr, required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_NULL_TABLE)
        return 1;

    MtaSaModernGameModuleApi api{};
    api.struct_size = sizeof(api);
    api.abi_version = MTA_SAMODERN_GAME_MODULE_ABI_VERSION;
    api.capabilities = required;
    api.start = &FakeStart;
    api.stop = &FakeStop;
    api.get_state = &FakeGetState;
    api.set_paused = &FakeSetPaused;
    api.get_runtime_state = &FakeGetRuntimeState;
    api.get_frame_info = &FakeGetFrameInfo;

    api.struct_size = static_cast<uint32_t>(offsetof(MtaSaModernGameModuleApi, get_frame_info));
    if (client.BindApi(&api, required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_STRUCT_TOO_SMALL)
        return 2;

    api.struct_size = sizeof(api);
    api.abi_version = 99u;
    if (client.BindApi(&api, required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_ABI_MISMATCH)
        return 3;

    api.abi_version = MTA_SAMODERN_GAME_MODULE_ABI_VERSION;
    api.capabilities = MTA_SAMODERN_CAP_LIFECYCLE;
    if (client.BindApi(&api, required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_CAPABILITY_MISSING)
        return 4;

    api.capabilities = required;
    api.get_frame_info = nullptr;
    if (client.BindApi(&api, required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_ENTRY_POINT_MISSING)
        return 5;

    api.get_frame_info = &FakeGetFrameInfo;
    if (!client.BindApi(&api, required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE)
        return 6;
    if (!client.IsBound() || !client.HasCapability(required))
        return 7;

    uint32_t startError = 0;
    if (client.Start(&startError) != MTA_SAMODERN_OK || startError != 42u)
        return 8;
    if (client.Stop() != MTA_SAMODERN_OK)
        return 9;
    if (client.GetState() != 3u)
        return 10;
    uint32_t runtimeState = MTA_SAMODERN_STATE_STOPPED;
    if (client.GetRuntimeState(&runtimeState) != MTA_SAMODERN_OK ||
        runtimeState != MTA_SAMODERN_STATE_RUNNING)
        return 11;
    if (client.SetPaused(true) != MTA_SAMODERN_OK)
        return 12;
    const MtaSaModernVec3 velocity{};
    if (client.SetEntityVelocity(1u, &velocity) != MTA_SAMODERN_UNSUPPORTED)
        return 12;
    if (client.SetLocalPlayerModel(
            1u, 7u, 1u) != MTA_SAMODERN_UNSUPPORTED)
        return 13;

    MtaSaModernFrameInfo frame{};
    if (client.GetFrameInfo(&frame) != MTA_SAMODERN_OK ||
        frame.struct_size != sizeof(frame) || frame.frame_number != 123u)
        return 14;

    client.Reset();
    if (client.IsBound() || client.Start() != MTA_SAMODERN_NOT_READY)
        return 15;

#if defined(_WIN32)
    if (client.BindFromModule(GetModuleHandleA(nullptr), required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_ENTRY_POINT_MISSING)
        return 15;
#endif

    return 0;
}
