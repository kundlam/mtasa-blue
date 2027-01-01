/*
 * First loadable x64 module for the sa_modern host bridge.
 *
 * This is deliberately a bootstrap boundary, not a CGame implementation.
 * The versioned module API is the narrow C ABI that the future x64 Core loader
 * will consume. It exposes only operations already represented by the host ABI.
 */
#include "MtaSaModernGameModuleApi.h"
#include "MtaSaModernGameSession.h"

#include <cstddef>
#include <cstdint>

namespace
{
    MtaSaModernGameSession g_session;

    int32_t MTA_SAMODERN_GAME_MODULE_CALL Start(uint32_t* errorOut)
    {
        if (g_session.IsAttached())
            return MTA_SAMODERN_INVALID_ARGUMENT;

        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        constexpr uint64_t required =
            MTA_SAMODERN_CAP_LIFECYCLE |
            MTA_SAMODERN_CAP_FRAME_CALLBACKS |
            MTA_SAMODERN_CAP_LOCAL_PLAYER |
            MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION |
            MTA_SAMODERN_CAP_STREAMING |
            MTA_SAMODERN_CAP_MODEL_REFERENCES |
            MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT |
            MTA_SAMODERN_CAP_LOCAL_PAD_INPUT |
            MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK |
            MTA_SAMODERN_CAP_CONTROLLER_CONFIG |
            MTA_SAMODERN_CAP_GAME_STATE;

        const bool started = g_session.StartFromCurrentProcess(
            required, nullptr, nullptr, &error);

        if (errorOut)
            *errorOut = static_cast<uint32_t>(error);

        return started ? MTA_SAMODERN_OK : MTA_SAMODERN_FAILED;
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL Stop()
    {
        return g_session.Stop();
    }

    uint32_t MTA_SAMODERN_GAME_MODULE_CALL GetState()
    {
        return static_cast<uint32_t>(g_session.GetState());
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetPaused(int32_t paused)
    {
        if (paused != 0 && paused != 1)
            return MTA_SAMODERN_INVALID_ARGUMENT;

        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().SetWorldPaused(paused != 0);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL GetFrameInfo(MtaSaModernFrameInfo* frameOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().GetFrameInfo(frameOut);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL GetLocalPlayer(MtaSaModernEntityHandle* entityOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().GetLocalPlayerHandle(entityOut);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL GetEntityState(
        MtaSaModernEntityHandle entity, MtaSaModernEntityState* stateOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().GetEntityState(entity, stateOut);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetEntityTransform(
        MtaSaModernEntityHandle entity, const MtaSaModernTransform* transform)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().SetEntityTransform(entity, transform);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetEntityVelocity(
        MtaSaModernEntityHandle entity, const MtaSaModernVec3* velocity)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().SetEntityVelocity(entity, velocity);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetEntityHealth(
        MtaSaModernEntityHandle entity, float health, float armour)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().SetEntityHealth(entity, health, armour);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetEntityVisible(
        MtaSaModernEntityHandle entity, int32_t visible)
    {
        if (visible != 0 && visible != 1)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().SetEntityVisible(entity, visible != 0);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetEntityUsesCollision(
        MtaSaModernEntityHandle entity, int32_t enabled)
    {
        if (enabled != 0 && enabled != 1)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().SetEntityUsesCollision(entity, enabled != 0);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL RequestModel(uint32_t modelId, uint32_t flags)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().RequestModel(modelId, flags);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL IsModelLoaded(uint32_t modelId, int32_t* loadedOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().IsModelLoaded(modelId, loadedOut);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL AcquireModelReference(
        uint32_t modelId, uint32_t flags, MtaSaModernModelReferenceHandle* referenceOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().AcquireModelReference(modelId, flags, referenceOut);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL ReleaseModelReference(
        MtaSaModernModelReferenceHandle reference)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().ReleaseModelReference(reference);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetLocalPlayerModel(
        MtaSaModernEntityHandle player, uint32_t modelId,
        MtaSaModernModelReferenceHandle modelReference)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().SetLocalPlayerModel(player, modelId, modelReference);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL GetControllerKey(
        uint32_t action, uint32_t controllerType, int32_t* keyOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;
        return g_session.GetApi().GetControllerKey(action, controllerType, keyOut);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL GetGameState(uint32_t* flagsOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;
        return g_session.GetApi().GetGameState(flagsOut);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetCallbacks(
        const MtaSaModernCallbacks* callbacks, void* user)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;
        return g_session.SetObserverCallbacks(callbacks, user);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL GetLocalPadState(MtaSaModernControllerState* stateOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;
        return g_session.GetApi().GetLocalPadState(stateOut);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetLocalPadHornState(int32_t active)
    {
        if (active != 0 && active != 1)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;
        return g_session.GetApi().SetLocalPadHornState(active != 0);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetLocalPadPreviousState(
        const MtaSaModernControllerState* state)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;
        return g_session.GetApi().SetLocalPadPreviousState(state);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL SetLocalPadState(const MtaSaModernControllerState* state)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;
        return g_session.GetApi().SetLocalPadState(state);
    }

    int32_t MTA_SAMODERN_GAME_MODULE_CALL GetRuntimeState(uint32_t* stateOut)
    {
        if (!g_session.IsAttached())
            return MTA_SAMODERN_NOT_READY;

        return g_session.GetApi().GetRuntimeState(stateOut);
    }

    const MtaSaModernGameModuleApi g_moduleApi = {
        sizeof(MtaSaModernGameModuleApi),
        MTA_SAMODERN_GAME_MODULE_ABI_VERSION,
        MTA_SAMODERN_CAP_LIFECYCLE |
            MTA_SAMODERN_CAP_FRAME_CALLBACKS |
            MTA_SAMODERN_CAP_LOCAL_PLAYER |
            MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION |
            MTA_SAMODERN_CAP_STREAMING |
            MTA_SAMODERN_CAP_MODEL_REFERENCES |
            MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT |
            MTA_SAMODERN_CAP_LOCAL_PAD_INPUT |
            MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK |
            MTA_SAMODERN_CAP_CONTROLLER_CONFIG |
            MTA_SAMODERN_CAP_GAME_STATE,
        &Start,
        &Stop,
        &GetState,
        &SetPaused,
        &GetFrameInfo,
        &GetLocalPlayer,
        &GetEntityState,
        &SetEntityTransform,
        &SetEntityVelocity,
        &SetEntityHealth,
        &SetEntityVisible,
        &SetEntityUsesCollision,
        &RequestModel,
        &IsModelLoaded,
        &AcquireModelReference,
        &ReleaseModelReference,
        &SetLocalPlayerModel,
        &GetRuntimeState,
        &GetLocalPadState,
        &SetLocalPadState,
        &SetLocalPadPreviousState,
        &SetLocalPadHornState,
        &SetCallbacks,
        &GetControllerKey,
        &GetGameState
    };
}

MTA_SAMODERN_GAME_MODULE_EXPORT const MtaSaModernGameModuleApi*
MTA_SAMODERN_GAME_MODULE_CALL MtaSaModernGame_GetApi(
    uint32_t requestedAbiVersion, uint32_t callerStructSize)
{
    constexpr size_t minimumSize =
        offsetof(MtaSaModernGameModuleApi, get_local_player);

    if (requestedAbiVersion != MTA_SAMODERN_GAME_MODULE_ABI_VERSION ||
        callerStructSize < minimumSize)
        return nullptr;

    return &g_moduleApi;
}

/*
 * Keep the original symbol surface for the standalone host loader. The Core
 * should use the versioned table above rather than resolving these separately.
 */
MTA_SAMODERN_GAME_MODULE_EXPORT int32_t MTA_SAMODERN_CALL
MtaSaModernGame_Start(uint32_t* errorOut)
{
    return Start(errorOut);
}

MTA_SAMODERN_GAME_MODULE_EXPORT int32_t MTA_SAMODERN_CALL
MtaSaModernGame_Stop()
{
    return Stop();
}

MTA_SAMODERN_GAME_MODULE_EXPORT uint32_t MTA_SAMODERN_CALL
MtaSaModernGame_GetState()
{
    return GetState();
}

MTA_SAMODERN_GAME_MODULE_EXPORT int32_t MTA_SAMODERN_CALL
MtaSaModernGame_SetPaused(int32_t paused)
{
    return SetPaused(paused);
}

MTA_SAMODERN_GAME_MODULE_EXPORT int32_t MTA_SAMODERN_CALL
MtaSaModernGame_GetFrameInfo(MtaSaModernFrameInfo* frameOut)
{
    return GetFrameInfo(frameOut);
}
