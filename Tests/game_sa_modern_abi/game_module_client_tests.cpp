#include "MtaSaModernGameModuleClient.h"

static_assert(MTA_SAMODERN_GAME_MODULE_STATE_DETACHED == 0);
static_assert(MTA_SAMODERN_GAME_MODULE_STATE_STOPPED == 6);
static_assert(MTA_SAMODERN_GAME_MODULE_STATE_FAILED == 7);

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

uint32_t g_fakeModuleState = MTA_SAMODERN_GAME_MODULE_STATE_READY;

uint32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetState()
{
    return g_fakeModuleState;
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

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetLocalPlayer(
    MtaSaModernEntityHandle* entityOut)
{
    if (!entityOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *entityOut = 0x1234u;
    return MTA_SAMODERN_OK;
}

MtaSaModernModelReferenceHandle g_fakeModelReference = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
uint32_t g_requestedModel = 0;

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeRequestModel(uint32_t modelId, uint32_t flags)
{
    if (flags != 0)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_requestedModel = modelId;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeIsModelLoaded(uint32_t modelId, int32_t* loadedOut)
{
    if (!loadedOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *loadedOut = (modelId == g_requestedModel) ? 1 : 0;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeAcquireModelReference(
    uint32_t modelId, uint32_t flags, MtaSaModernModelReferenceHandle* referenceOut)
{
    if (!referenceOut || flags != 0)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_requestedModel = modelId;
    g_fakeModelReference = 0x5678u;
    *referenceOut = g_fakeModelReference;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeReleaseModelReference(
    MtaSaModernModelReferenceHandle reference)
{
    if (reference == MTA_SAMODERN_INVALID_MODEL_REFERENCE ||
        reference != g_fakeModelReference)
        return MTA_SAMODERN_INVALID_HANDLE;
    g_fakeModelReference = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetEntityState(
    MtaSaModernEntityHandle entity,
    MtaSaModernEntityState* stateOut)
{
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity != 0x1234u)
        return MTA_SAMODERN_INVALID_HANDLE;
    stateOut->flags = MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE |
        MTA_SAMODERN_ENTITY_FLAG_AIMING_GUN |
        MTA_SAMODERN_ENTITY_FLAG_DEAD |
        MTA_SAMODERN_ENTITY_FLAG_DETONATOR_EQUIPPED |
        MTA_SAMODERN_ENTITY_FLAG_ENTERING_VEHICLE;
    stateOut->health = 100.0f;
    return MTA_SAMODERN_OK;
}
}

MtaSaModernControllerState g_padState{};
MtaSaModernControllerState g_previousPadState{};
bool g_moduleHornActive = false;

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeSetCallbacks(
    const MtaSaModernCallbacks*, void*)
{
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetLocalPadState(
    MtaSaModernControllerState* stateOut)
{
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *stateOut = g_padState;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeSetLocalPadState(
    const MtaSaModernControllerState* state)
{
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_padState = *state;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeSetLocalPadPreviousState(
    const MtaSaModernControllerState* state)
{
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_previousPadState = *state;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeSetLocalPadHornState(int32_t active)
{
    if (active != 0 && active != 1)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_moduleHornActive = active != 0;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetControllerKey(
    uint32_t action, uint32_t controllerType, int32_t* keyOut)
{
    if (!keyOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (action >= 60 || controllerType >= 4)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *keyOut = static_cast<int32_t>(action * 100 + controllerType);
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL FakeGetGameState(uint32_t* flagsOut)
{
    if (!flagsOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *flagsOut = MTA_SAMODERN_GAME_STATE_GAMEPLAY_ACTIVE |
                MTA_SAMODERN_GAME_STATE_LOCAL_PLAYER;
    return MTA_SAMODERN_OK;
}

int main()
{
    constexpr uint64_t required =
        MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS |
        MTA_SAMODERN_CAP_LOCAL_PLAYER | MTA_SAMODERN_CAP_STREAMING |
        MTA_SAMODERN_CAP_MODEL_REFERENCES | MTA_SAMODERN_CAP_CONTROLLER_CONFIG |
        MTA_SAMODERN_CAP_GAME_STATE;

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
    api.get_local_player = &FakeGetLocalPlayer;
    api.get_entity_state = &FakeGetEntityState;
    api.request_model = &FakeRequestModel;
    api.is_model_loaded = &FakeIsModelLoaded;
    api.acquire_model_reference = &FakeAcquireModelReference;
    api.release_model_reference = &FakeReleaseModelReference;
    api.get_controller_key = &FakeGetControllerKey;
    api.get_game_state = &FakeGetGameState;

    MtaSaModernGameModuleApi legacyApi = api;
    legacyApi.capabilities &= ~(MTA_SAMODERN_CAP_CONTROLLER_CONFIG | MTA_SAMODERN_CAP_GAME_STATE);
    legacyApi.struct_size = static_cast<uint32_t>(
        offsetof(MtaSaModernGameModuleApi, get_local_pad_state));
    constexpr uint64_t legacyRequired =
        required & ~(MTA_SAMODERN_CAP_CONTROLLER_CONFIG | MTA_SAMODERN_CAP_GAME_STATE);
    if (!client.BindApi(&legacyApi, legacyRequired, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE)
        return 22;

    api.struct_size = static_cast<uint32_t>(offsetof(MtaSaModernGameModuleApi, get_frame_info));
    if (client.BindApi(&api, required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_STRUCT_TOO_SMALL)
        return 2;

    api.struct_size = sizeof(api);
    api.abi_version = 1u;
    if (client.BindApi(&api, required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_ABI_MISMATCH)
        return 35;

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
    int32_t controllerKey = 0;
    if (client.GetControllerKey(42u, 3u, &controllerKey) != MTA_SAMODERN_OK ||
        controllerKey != 4203)
        return 31;
    if (client.GetControllerKey(42u, 3u, nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 32;
    uint32_t gameStateFlags = 0;
    if (client.GetGameState(&gameStateFlags) != MTA_SAMODERN_OK ||
        gameStateFlags != (MTA_SAMODERN_GAME_STATE_GAMEPLAY_ACTIVE |
                           MTA_SAMODERN_GAME_STATE_LOCAL_PLAYER))
        return 33;
    if (client.GetGameState(nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 34;

    uint32_t startError = 0;
    if (client.Start(&startError) != MTA_SAMODERN_OK || startError != 42u)
        return 8;
    if (client.Stop() != MTA_SAMODERN_OK)
        return 9;
    if (client.GetState() != MTA_SAMODERN_GAME_MODULE_STATE_READY)
        return 10;
    g_fakeModuleState = MTA_SAMODERN_GAME_MODULE_STATE_STOPPED;
    if (client.GetState() != MTA_SAMODERN_GAME_MODULE_STATE_STOPPED)
        return 43;
    uint32_t runtimeState = MTA_SAMODERN_STATE_STOPPED;
    if (client.GetRuntimeState(&runtimeState) != MTA_SAMODERN_OK ||
        runtimeState != MTA_SAMODERN_STATE_RUNNING)
        return 11;
    if (client.SetPaused(true) != MTA_SAMODERN_OK)
        return 12;
    const MtaSaModernVec3 velocity{};
    if (client.SetEntityVelocity(1u, &velocity) != MTA_SAMODERN_UNSUPPORTED)
        return 13;
    if (client.SetLocalPlayerModel(
            1u, 7u, 1u) != MTA_SAMODERN_UNSUPPORTED)
        return 14;
    if (client.RequestModel(1000u, 0u) != MTA_SAMODERN_OK)
        return 36;
    int32_t modelLoaded = 0;
    if (client.IsModelLoaded(1000u, &modelLoaded) != MTA_SAMODERN_OK ||
        modelLoaded != 1)
        return 37;
    if (client.IsModelLoaded(1000u, nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 38;
    MtaSaModernModelReferenceHandle modelReference = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
    if (client.AcquireModelReference(1000u, 0u, &modelReference) != MTA_SAMODERN_OK ||
        modelReference != 0x5678u)
        return 39;
    if (client.AcquireModelReference(1000u, 0u, nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 40;
    if (client.ReleaseModelReference(modelReference) != MTA_SAMODERN_OK ||
        g_fakeModelReference != MTA_SAMODERN_INVALID_MODEL_REFERENCE)
        return 41;
    if (client.ReleaseModelReference(modelReference) != MTA_SAMODERN_INVALID_HANDLE ||
        client.ReleaseModelReference(MTA_SAMODERN_INVALID_MODEL_REFERENCE) != MTA_SAMODERN_INVALID_HANDLE)
        return 42;

    MtaSaModernFrameInfo frame{};
    if (client.GetFrameInfo(&frame) != MTA_SAMODERN_OK ||
        frame.struct_size != sizeof(frame) || frame.frame_number != 123u)
        return 15;

    MtaSaModernEntityHandle localPlayer = MTA_SAMODERN_INVALID_ENTITY;
    if (client.GetLocalPlayer(&localPlayer) != MTA_SAMODERN_OK ||
        localPlayer != 0x1234u)
        return 29;
    MtaSaModernEntityState entityState{};
    entityState.struct_size = sizeof(entityState);
    if (client.GetEntityState(localPlayer, &entityState) != MTA_SAMODERN_OK ||
        (entityState.flags & MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE) == 0 ||
        (entityState.flags & MTA_SAMODERN_ENTITY_FLAG_AIMING_GUN) == 0 ||
        (entityState.flags & MTA_SAMODERN_ENTITY_FLAG_DEAD) == 0 ||
        (entityState.flags & MTA_SAMODERN_ENTITY_FLAG_DETONATOR_EQUIPPED) == 0 ||
        (entityState.flags & MTA_SAMODERN_ENTITY_FLAG_ENTERING_VEHICLE) == 0)
        return 30;

    api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PAD_INPUT;
    api.capabilities |= MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK;
    api.get_local_pad_state = &FakeGetLocalPadState;
    api.set_callbacks = &FakeSetCallbacks;
    api.set_local_pad_state = &FakeSetLocalPadState;
    api.set_local_pad_previous_state = &FakeSetLocalPadPreviousState;
    api.set_local_pad_horn_state = &FakeSetLocalPadHornState;
    if (!client.BindApi(&api, required | MTA_SAMODERN_CAP_LOCAL_PAD_INPUT |
        MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK, &error))
        return 18;
    MtaSaModernControllerState padIn{};
    padIn.left_stick_y = -100;
    padIn.button_triangle = 255;
    if (client.SetLocalPadState(&padIn) != MTA_SAMODERN_OK)
        return 19;
    MtaSaModernControllerState padOut{};
    if (client.GetLocalPadState(&padOut) != MTA_SAMODERN_OK ||
        padOut.left_stick_y != -100 || padOut.button_triangle != 255)
        return 20;
    if (client.GetLocalPadState(nullptr) != MTA_SAMODERN_INVALID_ARGUMENT ||
        client.SetLocalPadState(nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 21;
    if (client.SetLocalPadPreviousState(&padIn) != MTA_SAMODERN_OK ||
        g_previousPadState.left_stick_y != -100)
        return 26;
    if (client.SetLocalPadPreviousState(nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 27;
    if (client.SetLocalPadHornState(true) != MTA_SAMODERN_OK ||
        !g_moduleHornActive)
        return 28;

    MtaSaModernCallbacks callbacks{};
    callbacks.struct_size = sizeof(callbacks);
    if (client.SetCallbacks(&callbacks, nullptr) != MTA_SAMODERN_OK)
        return 23;

    client.Reset();
    if (client.IsBound() || client.Start() != MTA_SAMODERN_NOT_READY)
        return 16;

#if defined(_WIN32)
    if (client.BindFromModule(GetModuleHandleA(nullptr), required, &error) ||
        error != MTA_SAMODERN_GAME_MODULE_API_ERROR_ENTRY_POINT_MISSING)
        return 17;
#endif

    return 0;
}
