#include "MtaSaModernGameSession.h"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <unordered_map>

namespace
{
    int g_failures = 0;
    MtaSaModernCallbacks g_fakeHostCallbacks{};
    void* g_fakeHostCallbacksUser = nullptr;
    uint32_t g_fakeSetCallbacksCalls = 0;
    uint32_t g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
    bool g_fakeRejectCallbackRemoval = false;
    bool g_lastPaused = false;
    MtaSaModernTransform g_lastTransform{};
    MtaSaModernVec3 g_lastVelocity{};
    float g_lastHealth = 0.0f;
    float g_lastArmour = 0.0f;
    bool g_lastVisible = false;
    bool g_lastUsesCollision = false;
    uint32_t g_lastRequestedModelId = 0;
    uint32_t g_lastModelRequestFlags = 0;
    bool g_testModelLoaded = true;
    MtaSaModernModelReferenceHandle g_nextTestModelReference = 100;
    MtaSaModernModelReferenceHandle g_lastAcquiredModelReference =
        MTA_SAMODERN_INVALID_MODEL_REFERENCE;
    std::unordered_map<MtaSaModernModelReferenceHandle, uint32_t> g_activeModelReferences;
    MtaSaModernModelReferenceHandle g_currentPlayerModelReference =
        MTA_SAMODERN_INVALID_MODEL_REFERENCE;
    uint32_t g_currentPlayerModelId = 0;
    uint32_t g_modelReferenceAcquireCalls = 0;
    uint32_t g_modelReferenceReleaseCalls = 0;
    uint32_t g_lastModelReferenceModelId = 0;
    const MtaSaModernEntityHandle g_testLocalPlayerHandle = UINT64_C(0x0000000100000001);

#define CHECK(condition) \
    do \
    { \
        if (!(condition)) \
        { \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #condition "\n"; \
            ++g_failures; \
        } \
    } while (false)

    MtaSaModernResult MTA_SAMODERN_CALL GetRuntimeState(void*, uint32_t* stateOut)
    {
        if (!stateOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        *stateOut = g_fakeRuntimeState;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetCallbacks(
        void*,
        const MtaSaModernCallbacks* callbacks,
        void* user)
    {
        ++g_fakeSetCallbacksCalls;
        if (!callbacks)
        {
            if (g_fakeRuntimeState == MTA_SAMODERN_STATE_STOPPED)
            {
                // The host clears callbacks while completing terminal shutdown,
                // even though a later unregister request returns NOT_READY.
                g_fakeHostCallbacks = {};
                g_fakeHostCallbacksUser = nullptr;
                return MTA_SAMODERN_NOT_READY;
            }
            if (g_fakeRejectCallbackRemoval)
                return MTA_SAMODERN_WRONG_THREAD;
            g_fakeHostCallbacks = {};
            g_fakeHostCallbacksUser = nullptr;
            return MTA_SAMODERN_OK;
        }
        if (g_fakeRuntimeState == MTA_SAMODERN_STATE_STOPPED ||
            g_fakeRuntimeState == MTA_SAMODERN_STATE_FAILED ||
            g_fakeRuntimeState == MTA_SAMODERN_STATE_STOPPING)
            return MTA_SAMODERN_NOT_READY;
        if (callbacks->struct_size < offsetof(MtaSaModernCallbacks, on_engine_ready))
            return MTA_SAMODERN_INVALID_ARGUMENT;

        g_fakeHostCallbacks = *callbacks;
        g_fakeHostCallbacksUser = user;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL GetFrameInfo(void*, MtaSaModernFrameInfo* frameOut)
    {
        if (frameOut)
        {
            frameOut->struct_size = sizeof(MtaSaModernFrameInfo);
            frameOut->frame_number = 23;
            frameOut->delta_seconds = 0.04;
            frameOut->elapsed_seconds = 12.5;
        }
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetWorldPaused(void*, int32_t paused)
    {
        if (paused != 0 && paused != 1)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        g_lastPaused = paused != 0;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL GetLocalPlayer(
        void*, MtaSaModernEntityHandle* entityOut)
    {
        if (!entityOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        *entityOut = g_testLocalPlayerHandle;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL GetEntityState(
        void*, MtaSaModernEntityHandle entity, MtaSaModernEntityState* stateOut)
    {
        if (!stateOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (entity != g_testLocalPlayerHandle)
            return MTA_SAMODERN_INVALID_HANDLE;

        stateOut->struct_size = static_cast<uint32_t>(sizeof(*stateOut));
        stateOut->kind = MTA_SAMODERN_ENTITY_PED;
        stateOut->model_id = 7;
        stateOut->transform.position = {10.0f, 20.0f, 30.0f};
        stateOut->transform.rotation = {0.0f, 0.0f, 1.5f};
        stateOut->velocity = {1.0f, 2.0f, 3.0f};
        stateOut->health = 87.0f;
        stateOut->armour = 25.0f;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetEntityTransform(
        void*, MtaSaModernEntityHandle entity, const MtaSaModernTransform* transform)
    {
        if (!transform)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (entity != g_testLocalPlayerHandle)
            return MTA_SAMODERN_INVALID_HANDLE;
        g_lastTransform = *transform;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetEntityVelocity(
        void*, MtaSaModernEntityHandle entity, const MtaSaModernVec3* velocity)
    {
        if (!velocity)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (entity != g_testLocalPlayerHandle)
            return MTA_SAMODERN_INVALID_HANDLE;
        g_lastVelocity = *velocity;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetEntityHealth(
        void*, MtaSaModernEntityHandle entity, float health, float armour)
    {
        if (entity != g_testLocalPlayerHandle)
            return MTA_SAMODERN_INVALID_HANDLE;
        g_lastHealth = health;
        g_lastArmour = armour;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetEntityVisible(
        void*, MtaSaModernEntityHandle entity, int32_t visible)
    {
        if (entity != g_testLocalPlayerHandle)
            return MTA_SAMODERN_INVALID_HANDLE;
        if (visible != 0 && visible != 1)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        g_lastVisible = visible != 0;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetEntityUsesCollision(
        void*, MtaSaModernEntityHandle entity, int32_t enabled)
    {
        if (entity != g_testLocalPlayerHandle)
            return MTA_SAMODERN_INVALID_HANDLE;
        if (enabled != 0 && enabled != 1)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        g_lastUsesCollision = enabled != 0;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL RequestModel(
        void*, uint32_t modelId, uint32_t flags)
    {
        g_lastRequestedModelId = modelId;
        g_lastModelRequestFlags = flags;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL IsModelLoaded(
        void*, uint32_t modelId, int32_t* loadedOut)
    {
        if (!loadedOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (modelId != 7)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        *loadedOut = g_testModelLoaded ? 1 : 0;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL AcquireModelReference(
        void*,
        uint32_t modelId,
        uint32_t flags,
        MtaSaModernModelReferenceHandle* referenceOut)
    {
        if (!referenceOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (flags & ~MTA_SAMODERN_MODEL_REQUEST_PRIORITY)
            return MTA_SAMODERN_INVALID_ARGUMENT;

        *referenceOut = g_nextTestModelReference++;
        g_lastAcquiredModelReference = *referenceOut;
        g_activeModelReferences[*referenceOut] = modelId;
        g_lastModelReferenceModelId = modelId;
        ++g_modelReferenceAcquireCalls;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL ReleaseModelReference(
        void*,
        MtaSaModernModelReferenceHandle reference)
    {
        if (reference == MTA_SAMODERN_INVALID_MODEL_REFERENCE ||
            g_activeModelReferences.find(reference) == g_activeModelReferences.end())
            return MTA_SAMODERN_INVALID_HANDLE;
        if (reference == g_currentPlayerModelReference)
            return MTA_SAMODERN_IN_USE;

        g_activeModelReferences.erase(reference);
        ++g_modelReferenceReleaseCalls;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernControllerState g_fakePadState{};
    MtaSaModernControllerState g_fakePreviousPadState{};
    bool g_fakeHornActive = false;

    MtaSaModernResult MTA_SAMODERN_CALL GetLocalPadState(
        void*, MtaSaModernControllerState* stateOut)
    {
        if (!stateOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        *stateOut = g_fakePadState;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetLocalPadState(
        void*, const MtaSaModernControllerState* state)
    {
        if (!state)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        g_fakePadState = *state;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetLocalPadPreviousState(
        void*, const MtaSaModernControllerState* state)
    {
        if (!state)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        g_fakePreviousPadState = *state;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetLocalPadHornState(
        void*, int32_t active)
    {
        if (active != 0 && active != 1)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        g_fakeHornActive = active != 0;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL GetControllerKey(
        void*, uint32_t action, uint32_t controllerType, int32_t* keyOut)
    {
        if (!keyOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (action >= 60 || controllerType >= 4)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        *keyOut = static_cast<int32_t>(action * 100 + controllerType);
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL GetGameState(
        void*, uint32_t* flagsOut)
    {
        if (!flagsOut)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        *flagsOut = MTA_SAMODERN_GAME_STATE_FRONTEND |
                    MTA_SAMODERN_GAME_STATE_MENU_OPEN |
                    MTA_SAMODERN_GAME_STATE_LOCAL_PLAYER;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernApi MakeLifecycleApi()
    {
        MtaSaModernApi api{};
        api.struct_size = static_cast<uint32_t>(sizeof(api));
        api.abi_version = MTA_SAMODERN_ABI_VERSION;
        api.capabilities = MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS;
        api.get_runtime_state = &GetRuntimeState;
        api.set_callbacks = &SetCallbacks;
        api.get_frame_info = &GetFrameInfo;
        api.set_world_paused = &SetWorldPaused;
        return api;
    }

    MtaSaModernApi MakeStreamingApi()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_STREAMING;
        api.request_model = &RequestModel;
        api.is_model_loaded = &IsModelLoaded;
        return api;
    }

    MtaSaModernApi MakeModelReferencesApi()
    {
        MtaSaModernApi api = MakeStreamingApi();
        api.capabilities |= MTA_SAMODERN_CAP_MODEL_REFERENCES;
        api.acquire_model_reference = &AcquireModelReference;
        api.release_model_reference = &ReleaseModelReference;
        return api;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetLocalPlayerModel(
        void*,
        MtaSaModernEntityHandle player,
        uint32_t modelId,
        MtaSaModernModelReferenceHandle modelReference)
    {
        if (player != g_testLocalPlayerHandle)
            return MTA_SAMODERN_INVALID_HANDLE;

        const auto lease = g_activeModelReferences.find(modelReference);
        if (lease == g_activeModelReferences.end())
            return MTA_SAMODERN_INVALID_HANDLE;
        if (lease->second != modelId)
            return MTA_SAMODERN_INVALID_ARGUMENT;
        if (!g_testModelLoaded)
            return MTA_SAMODERN_NOT_READY;

        g_currentPlayerModelReference = modelReference;
        g_currentPlayerModelId = modelId;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernApi MakeLocalPlayerMutationApi()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER |
                            MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION;
        api.get_local_player = &GetLocalPlayer;
        api.get_entity_state = &GetEntityState;
        api.set_entity_transform = &SetEntityTransform;
        api.set_entity_velocity = &SetEntityVelocity;
        api.set_entity_health = &SetEntityHealth;
        api.set_entity_visible = &SetEntityVisible;
        api.set_entity_uses_collision = &SetEntityUsesCollision;
        return api;
    }

    MtaSaModernApi MakeLocalPadInputApi()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PAD_INPUT;
        api.get_local_pad_state = &GetLocalPadState;
        api.set_local_pad_state = &SetLocalPadState;
        api.set_local_pad_previous_state = &SetLocalPadPreviousState;
        api.set_local_pad_horn_state = &SetLocalPadHornState;
        return api;
    }

    MtaSaModernApi MakeControllerConfigApi()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_CONTROLLER_CONFIG;
        api.get_controller_key = &GetControllerKey;
        return api;
    }

    MtaSaModernApi MakeGameStateApi()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_GAME_STATE;
        api.get_game_state = &GetGameState;
        return api;
    }

    MtaSaModernApi MakeLocalPlayerModelAssignmentApi()
    {
        MtaSaModernApi api = MakeModelReferencesApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER |
                            MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT;
        api.get_local_player = &GetLocalPlayer;
        api.get_entity_state = &GetEntityState;
        api.set_local_player_model = &SetLocalPlayerModel;
        return api;
    }

    MtaSaModernApi& HostApi()
    {
        static MtaSaModernApi api = MakeLifecycleApi();
        return api;
    }

    void TestValidLifecycleTable()
    {
        const MtaSaModernApi api = MakeLifecycleApi();
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS) == MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestValidLocalPlayerTable()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER;
        api.get_local_player = &GetLocalPlayer;
        api.get_entity_state = &GetEntityState;
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_LOCAL_PLAYER) == MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestValidLocalPlayerMutationTable()
    {
        const MtaSaModernApi api = MakeLocalPlayerMutationApi();
        CHECK(MtaSaModernValidateApi(
                  &api,
                  MTA_SAMODERN_CAP_LOCAL_PLAYER |
                      MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) ==
              MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestValidStreamingTable()
    {
        const MtaSaModernApi api = MakeStreamingApi();
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_STREAMING) ==
              MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestRejectsStreamingCapabilityWithoutLoadedQuery()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_STREAMING;
        api.request_model = &RequestModel;
        CHECK(MtaSaModernValidateApi(&api, 0) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestRejectsIncompleteLocalPlayerMutationTable()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER |
                            MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION;
        api.get_local_player = &GetLocalPlayer;
        api.get_entity_state = &GetEntityState;
        CHECK(MtaSaModernValidateApi(&api, 0) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestRejectsLocalPlayerWithoutStateReader()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER;
        api.get_local_player = &GetLocalPlayer;
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestNullTable()
    {
        CHECK(MtaSaModernValidateApi(nullptr, 0) == MTA_SAMODERN_API_ERROR_NULL_TABLE);
    }

    void TestRejectsShortTable()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.struct_size = static_cast<uint32_t>(offsetof(MtaSaModernApi, context));
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_STRUCT_TOO_SMALL);
    }

    void TestRejectsAbiMismatch()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.abi_version++;
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_ABI_MISMATCH);
    }

    void TestRejectsMissingCapability()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_REMOTE_ENTITIES) == MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING);
    }

    void TestRejectsClaimedCapabilityWithoutFunctions()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER;
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestRejectsEntityCapabilityWithoutCompleteSlots()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_REMOTE_ENTITIES;
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestAcceptsShortTableWithLifecycleAndFrameOnly()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.struct_size = static_cast<uint32_t>(offsetof(MtaSaModernApi, get_local_player));
        CHECK(MtaSaModernValidateApi(
                  &api,
                  MTA_SAMODERN_CAP_LIFECYCLE |
                      MTA_SAMODERN_CAP_FRAME_CALLBACKS) ==
              MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestRejectsTruncatedLocalPlayerMutationTable()
    {
        MtaSaModernApi api = MakeLocalPlayerMutationApi();
        api.struct_size =
            static_cast<uint32_t>(offsetof(MtaSaModernApi, set_entity_uses_collision));
        CHECK(MtaSaModernValidateApi(
                  &api, MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestAcceptsAppendedFutureFields()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.struct_size += 64;
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_LIFECYCLE) == MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestValidModelReferencesTable()
    {
        const MtaSaModernApi api = MakeModelReferencesApi();
        CHECK(MtaSaModernValidateApi(
                  &api,
                  MTA_SAMODERN_CAP_STREAMING |
                      MTA_SAMODERN_CAP_MODEL_REFERENCES) ==
              MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestRejectsModelReferencesWithoutReleaseSlot()
    {
        MtaSaModernApi api = MakeModelReferencesApi();
        api.release_model_reference = nullptr;
        CHECK(MtaSaModernValidateApi(&api, 0) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestRejectsModelReferencesWithoutStreamingSlots()
    {
        MtaSaModernApi api = MakeModelReferencesApi();
        api.request_model = nullptr;
        CHECK(MtaSaModernValidateApi(&api, 0) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestHighLevelModelReferenceLeases()
    {
        MtaSaModernApi api = MakeModelReferencesApi();
        MtaSaModernGameApi gameApi;
        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        CHECK(gameApi.BindApi(
            &api,
            MTA_SAMODERN_CAP_STREAMING |
                MTA_SAMODERN_CAP_MODEL_REFERENCES,
            &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);

        g_modelReferenceAcquireCalls = 0;
        g_modelReferenceReleaseCalls = 0;
        g_activeModelReferences.clear();

        MtaSaModernModelReferenceHandle first =
            MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        MtaSaModernModelReferenceHandle second =
            MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        CHECK(gameApi.AcquireModelReference(
                  7, MTA_SAMODERN_MODEL_REQUEST_PRIORITY, &first) ==
              MTA_SAMODERN_OK);
        CHECK(gameApi.AcquireModelReference(7, 0, &second) == MTA_SAMODERN_OK);
        CHECK(first != MTA_SAMODERN_INVALID_MODEL_REFERENCE);
        CHECK(second != MTA_SAMODERN_INVALID_MODEL_REFERENCE);
        CHECK(first != second);
        CHECK(g_modelReferenceAcquireCalls == 2);
        CHECK(g_lastModelReferenceModelId == 7);

        CHECK(gameApi.ReleaseModelReference(first) == MTA_SAMODERN_OK);
        CHECK(gameApi.ReleaseModelReference(first) == MTA_SAMODERN_INVALID_HANDLE);
        CHECK(gameApi.ReleaseModelReference(second) == MTA_SAMODERN_OK);
        CHECK(g_modelReferenceReleaseCalls == 2);
        CHECK(gameApi.ReleaseModelReference(
                  MTA_SAMODERN_INVALID_MODEL_REFERENCE) ==
              MTA_SAMODERN_INVALID_HANDLE);
    }

    void TestGameStateCapability()
    {
        const MtaSaModernApi api = MakeGameStateApi();
        CHECK(MtaSaModernValidateApi(
                  &api, MTA_SAMODERN_CAP_GAME_STATE) ==
              MTA_SAMODERN_API_ERROR_NONE);

        MtaSaModernApi incomplete = api;
        incomplete.get_game_state = nullptr;
        CHECK(MtaSaModernValidateApi(&incomplete, 0) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);

        MtaSaModernGameApi gameApi;
        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        CHECK(gameApi.BindApi(&api, MTA_SAMODERN_CAP_GAME_STATE, &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);

        uint32_t flags = 0;
        CHECK(gameApi.GetGameState(&flags) == MTA_SAMODERN_OK);
        CHECK(flags == (MTA_SAMODERN_GAME_STATE_FRONTEND |
                        MTA_SAMODERN_GAME_STATE_MENU_OPEN |
                        MTA_SAMODERN_GAME_STATE_LOCAL_PLAYER));
        CHECK(gameApi.GetGameState(nullptr) == MTA_SAMODERN_INVALID_ARGUMENT);
    }

    void TestControllerConfigCapability()
    {
        const MtaSaModernApi api = MakeControllerConfigApi();
        CHECK(MtaSaModernValidateApi(
                  &api, MTA_SAMODERN_CAP_CONTROLLER_CONFIG) ==
              MTA_SAMODERN_API_ERROR_NONE);

        MtaSaModernApi incomplete = api;
        incomplete.get_controller_key = nullptr;
        CHECK(MtaSaModernValidateApi(&incomplete, 0) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);

        MtaSaModernGameApi gameApi;
        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        CHECK(gameApi.BindApi(
            &api, MTA_SAMODERN_CAP_CONTROLLER_CONFIG, &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);

        int32_t key = 0;
        CHECK(gameApi.GetControllerKey(42u, 3u, &key) == MTA_SAMODERN_OK);
        CHECK(key == 4203);
        CHECK(gameApi.GetControllerKey(42u, 3u, nullptr) ==
              MTA_SAMODERN_INVALID_ARGUMENT);
        CHECK(gameApi.GetControllerKey(60u, 0u, &key) ==
              MTA_SAMODERN_INVALID_ARGUMENT);
        CHECK(gameApi.GetControllerKey(0u, 4u, &key) ==
              MTA_SAMODERN_INVALID_ARGUMENT);
    }

    void TestLocalPadInputCapability()
    {
        const MtaSaModernApi api = MakeLocalPadInputApi();
        CHECK(MtaSaModernValidateApi(
                  &api, MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) ==
              MTA_SAMODERN_API_ERROR_NONE);

        MtaSaModernApi incomplete = api;
        incomplete.set_local_pad_state = nullptr;
        CHECK(MtaSaModernValidateApi(&incomplete, 0) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);

        MtaSaModernGameApi gameApi;
        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        CHECK(gameApi.BindApi(&api, MTA_SAMODERN_CAP_LOCAL_PAD_INPUT, &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);

        MtaSaModernControllerState input{};
        input.left_stick_x = -128;
        input.button_cross = 255;
        input.dpad_up = 255;
        CHECK(gameApi.SetLocalPadState(&input) == MTA_SAMODERN_OK);

        MtaSaModernControllerState output{};
        CHECK(gameApi.GetLocalPadState(&output) == MTA_SAMODERN_OK);
        CHECK(output.left_stick_x == -128);
        CHECK(output.button_cross == 255);
        CHECK(output.dpad_up == 255);
        CHECK(gameApi.GetLocalPadState(nullptr) == MTA_SAMODERN_INVALID_ARGUMENT);
        CHECK(gameApi.SetLocalPadState(nullptr) == MTA_SAMODERN_INVALID_ARGUMENT);
        CHECK(gameApi.SetLocalPadPreviousState(&input) == MTA_SAMODERN_OK);
        CHECK(g_fakePreviousPadState.button_cross == 255);
        CHECK(gameApi.SetLocalPadPreviousState(nullptr) == MTA_SAMODERN_INVALID_ARGUMENT);
        CHECK(gameApi.SetLocalPadHornState(true) == MTA_SAMODERN_OK);
        CHECK(g_fakeHornActive);
        CHECK(gameApi.SetLocalPadHornState(false) == MTA_SAMODERN_OK);
        CHECK(!g_fakeHornActive);
    }

    void TestValidLocalPlayerModelAssignmentTable()
    {
        const MtaSaModernApi api = MakeLocalPlayerModelAssignmentApi();
        CHECK(MtaSaModernValidateApi(
                  &api,
                  MTA_SAMODERN_CAP_LOCAL_PLAYER |
                      MTA_SAMODERN_CAP_STREAMING |
                      MTA_SAMODERN_CAP_MODEL_REFERENCES |
                      MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT) ==
              MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestRejectsModelAssignmentWithoutDependencies()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT;
        api.set_local_player_model = &SetLocalPlayerModel;
        CHECK(MtaSaModernValidateApi(&api, 0) ==
              MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING);
    }

    void TestRejectsModelAssignmentWithoutFunction()
    {
        MtaSaModernApi api = MakeLocalPlayerModelAssignmentApi();
        api.set_local_player_model = nullptr;
        CHECK(MtaSaModernValidateApi(&api, 0) ==
              MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestHighLevelLocalPlayerModelAssignment()
    {
        MtaSaModernApi api = MakeLocalPlayerModelAssignmentApi();
        MtaSaModernGameApi gameApi;
        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        const uint64_t required =
            MTA_SAMODERN_CAP_LOCAL_PLAYER |
            MTA_SAMODERN_CAP_STREAMING |
            MTA_SAMODERN_CAP_MODEL_REFERENCES |
            MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT;

        CHECK(gameApi.BindApi(&api, required, &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);

        MtaSaModernEntityHandle player = MTA_SAMODERN_INVALID_ENTITY;
        CHECK(gameApi.GetLocalPlayerHandle(&player) == MTA_SAMODERN_OK);
        CHECK(player == g_testLocalPlayerHandle);

        g_activeModelReferences.clear();
        g_currentPlayerModelReference = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        MtaSaModernModelReferenceHandle first =
            MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        MtaSaModernModelReferenceHandle second =
            MTA_SAMODERN_INVALID_MODEL_REFERENCE;

        CHECK(gameApi.AcquireModelReference(7, 0, &first) == MTA_SAMODERN_OK);
        CHECK(gameApi.SetLocalPlayerModel(player, 8, first) ==
              MTA_SAMODERN_INVALID_ARGUMENT);
        g_testModelLoaded = false;
        CHECK(gameApi.SetLocalPlayerModel(player, 7, first) ==
              MTA_SAMODERN_NOT_READY);
        g_testModelLoaded = true;
        CHECK(gameApi.SetLocalPlayerModel(player, 7, first) == MTA_SAMODERN_OK);
        CHECK(g_currentPlayerModelReference == first);
        CHECK(g_currentPlayerModelId == 7);
        CHECK(gameApi.ReleaseModelReference(first) == MTA_SAMODERN_IN_USE);

        CHECK(gameApi.AcquireModelReference(7, 0, &second) == MTA_SAMODERN_OK);
        CHECK(gameApi.SetLocalPlayerModel(player, 7, second) == MTA_SAMODERN_OK);
        CHECK(g_currentPlayerModelReference == second);

        // Switching the player's lease releases the old token for reuse.
        CHECK(gameApi.ReleaseModelReference(first) == MTA_SAMODERN_OK);
        CHECK(gameApi.ReleaseModelReference(second) == MTA_SAMODERN_IN_USE);
        CHECK(gameApi.SetLocalPlayerModel(
                  MTA_SAMODERN_INVALID_ENTITY, 7, second) ==
              MTA_SAMODERN_INVALID_HANDLE);

        g_currentPlayerModelReference = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        CHECK(gameApi.ReleaseModelReference(second) == MTA_SAMODERN_OK);
    }

    struct SessionObserverStats
    {
        uint32_t readyCalls = 0;
        uint32_t frameCalls = 0;
        uint32_t padUpdatedCalls = 0;
        uint32_t shutdownCalls = 0;
        MtaSaModernFrameInfo lastFrame{};
        MtaSaModernGameSession* stopSessionOnReady = nullptr;
        MtaSaModernResult readyStopResult = MTA_SAMODERN_FAILED;
        MtaSaModernGameSession* shutdownSession = nullptr;
        MtaSaModernModelReferenceHandle shutdownModelReference =
            MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        MtaSaModernResult shutdownReleaseResult = MTA_SAMODERN_FAILED;
    };

    void MTA_SAMODERN_CALL OnSessionReady(void* user)
    {
        auto* stats = static_cast<SessionObserverStats*>(user);
        if (stats)
        {
            ++stats->readyCalls;
            if (stats->stopSessionOnReady)
                stats->readyStopResult = stats->stopSessionOnReady->Stop();
        }
    }

    void MTA_SAMODERN_CALL OnSessionFrame(
        void* user,
        const MtaSaModernFrameInfo* frame)
    {
        auto* stats = static_cast<SessionObserverStats*>(user);
        if (!stats || !frame)
            return;
        ++stats->frameCalls;
        stats->lastFrame = *frame;
    }

    void MTA_SAMODERN_CALL OnSessionPadUpdated(
        void* user,
        const MtaSaModernFrameInfo* frame)
    {
        auto* stats = static_cast<SessionObserverStats*>(user);
        if (stats && frame)
            ++stats->padUpdatedCalls;
    }

    void MTA_SAMODERN_CALL OnSessionShutdown(void* user)
    {
        auto* stats = static_cast<SessionObserverStats*>(user);
        if (stats)
        {
            ++stats->shutdownCalls;
            if (stats->shutdownSession &&
                stats->shutdownModelReference !=
                    MTA_SAMODERN_INVALID_MODEL_REFERENCE)
            {
                stats->shutdownReleaseResult =
                    stats->shutdownSession->GetApi().ReleaseModelReference(
                        stats->shutdownModelReference);
            }
        }
    }

    void TestMtaSaModernGameSessionLifecycle()
    {
        const MtaSaModernApi api = MakeLifecycleApi();
        MtaSaModernGameSession session;
        SessionObserverStats stats;
        MtaSaModernCallbacks observer{};
        observer.struct_size = static_cast<uint32_t>(sizeof(observer));
        observer.on_engine_ready = &OnSessionReady;
        observer.on_frame_begin = &OnSessionFrame;
        observer.on_pad_updated = &OnSessionPadUpdated;
        observer.on_engine_shutdown = &OnSessionShutdown;

        g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
        g_fakeRejectCallbackRemoval = false;
        g_fakeHostCallbacks = {};
        g_fakeHostCallbacksUser = nullptr;
        g_fakeSetCallbacksCalls = 0;

        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        CHECK(session.StartWithApi(
            &api,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS,
            &observer,
            &stats,
            &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);
        CHECK(session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::READY);
        CHECK(stats.readyCalls == 1);
        CHECK(g_fakeSetCallbacksCalls == 1);
        CHECK(g_fakeHostCallbacks.on_frame_begin != nullptr);
        CHECK(g_fakeHostCallbacks.on_pad_updated != nullptr);
        CHECK(g_fakeHostCallbacksUser == &session);

        MtaSaModernFrameInfo frame{};
        frame.struct_size = static_cast<uint32_t>(sizeof(frame));
        frame.frame_number = 77;
        frame.delta_seconds = 0.02;
        frame.elapsed_seconds = 9.5;

        g_fakeHostCallbacks.on_frame_begin(g_fakeHostCallbacksUser, &frame);
        CHECK(session.GetState() == MtaSaModernGameSessionState::RUNNING);
        CHECK(stats.frameCalls == 1);
        CHECK(stats.lastFrame.frame_number == 77);
        g_fakeHostCallbacks.on_pad_updated(g_fakeHostCallbacksUser, &frame);
        CHECK(stats.padUpdatedCalls == 1);
        CHECK(session.SetObserverCallbacks(&observer, &stats) ==
              MTA_SAMODERN_OK);
        CHECK(g_fakeSetCallbacksCalls == 2);

        CHECK(session.Stop() == MTA_SAMODERN_OK);
        CHECK(!session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::STOPPED);
        CHECK(g_fakeSetCallbacksCalls == 3);
        CHECK(g_fakeHostCallbacks.on_frame_begin == nullptr);
        CHECK(g_fakeHostCallbacksUser == nullptr);
        CHECK(stats.shutdownCalls == 0);
    }

    void TestMtaSaModernGameSessionShutdownCallback()
    {
        const MtaSaModernApi api = MakeModelReferencesApi();
        MtaSaModernGameSession session;
        SessionObserverStats stats;
        stats.shutdownSession = &session;
        MtaSaModernCallbacks observer{};
        observer.struct_size = static_cast<uint32_t>(sizeof(observer));
        observer.on_engine_shutdown = &OnSessionShutdown;

        g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
        g_fakeRejectCallbackRemoval = false;
        g_fakeHostCallbacks = {};
        g_fakeHostCallbacksUser = nullptr;
        g_activeModelReferences.clear();
        g_modelReferenceAcquireCalls = 0;
        g_modelReferenceReleaseCalls = 0;

        CHECK(session.StartWithApi(
            &api,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS |
                MTA_SAMODERN_CAP_STREAMING |
                MTA_SAMODERN_CAP_MODEL_REFERENCES,
            &observer,
            &stats,
            nullptr));
        CHECK(session.IsAttached());
        CHECK(g_fakeHostCallbacks.on_engine_shutdown != nullptr);

        CHECK(session.GetApi().AcquireModelReference(
                  7, 0, &stats.shutdownModelReference) == MTA_SAMODERN_OK);
        CHECK(stats.shutdownModelReference !=
              MTA_SAMODERN_INVALID_MODEL_REFERENCE);

        const MtaSaModernEngineShutdownCallback shutdownCallback =
            g_fakeHostCallbacks.on_engine_shutdown;
        void* shutdownUser = g_fakeHostCallbacksUser;
        shutdownCallback(shutdownUser);
        g_fakeHostCallbacks = {};
        g_fakeHostCallbacksUser = nullptr;

        CHECK(stats.shutdownCalls == 1);
        CHECK(stats.shutdownReleaseResult == MTA_SAMODERN_OK);
        CHECK(g_modelReferenceReleaseCalls == 1);
        CHECK(g_activeModelReferences.empty());
        CHECK(!session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::STOPPED);
    }

    void TestMtaSaModernGameSessionDetachFailureKeepsSessionAttached()
    {
        const MtaSaModernApi api = MakeLifecycleApi();
        MtaSaModernGameSession session;

        g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
        g_fakeRejectCallbackRemoval = false;
        g_fakeHostCallbacks = {};
        g_fakeHostCallbacksUser = nullptr;

        CHECK(session.StartWithApi(
            &api,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS,
            nullptr,
            nullptr,
            nullptr));
        CHECK(session.IsAttached());

        g_fakeRejectCallbackRemoval = true;
        CHECK(session.Stop() == MTA_SAMODERN_WRONG_THREAD);
        CHECK(session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::READY);
        CHECK(g_fakeHostCallbacks.on_frame_begin != nullptr);

        g_fakeRejectCallbackRemoval = false;
        CHECK(session.Stop() == MTA_SAMODERN_OK);
        CHECK(!session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::STOPPED);
    }

    void TestMtaSaModernGameSessionStopAfterHostIsStopped()
    {
        const MtaSaModernApi api = MakeLifecycleApi();
        MtaSaModernGameSession session;

        g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
        g_fakeRejectCallbackRemoval = false;
        g_fakeHostCallbacks = {};
        g_fakeHostCallbacksUser = nullptr;

        CHECK(session.StartWithApi(
            &api,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS,
            nullptr,
            nullptr,
            nullptr));
        CHECK(session.IsAttached());

        // The real host has completed shutdown and flushed all leases, but the
        // MTA consumer missed its shutdown callback.
        g_fakeRuntimeState = MTA_SAMODERN_STATE_STOPPED;
        CHECK(session.Stop() == MTA_SAMODERN_OK);
        CHECK(!session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::STOPPED);
        CHECK(g_fakeHostCallbacks.on_frame_begin == nullptr);
        CHECK(g_fakeHostCallbacksUser == nullptr);
    }

    void TestMtaSaModernGameSessionRejectsStoppedHostAndCanRestart()
    {
        const MtaSaModernApi api = MakeLifecycleApi();
        MtaSaModernGameSession session;

        g_fakeRuntimeState = MTA_SAMODERN_STATE_STOPPED;
        g_fakeRejectCallbackRemoval = false;
        g_fakeHostCallbacks = {};
        g_fakeHostCallbacksUser = nullptr;

        CHECK(!session.StartWithApi(
            &api,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS,
            nullptr,
            nullptr,
            nullptr));
        CHECK(!session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::FAILED);

        g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
        CHECK(session.StartWithApi(
            &api,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS,
            nullptr,
            nullptr,
            nullptr));
        CHECK(session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::READY);
        CHECK(session.Stop() == MTA_SAMODERN_OK);
        CHECK(!session.IsAttached());
    }

    void TestMtaSaModernGameSessionRejectsUnsupportedRenderObserver()
    {
        const MtaSaModernApi api = MakeLifecycleApi();
        MtaSaModernGameSession session;
        SessionObserverStats stats;
        MtaSaModernCallbacks observer{};
        observer.struct_size = static_cast<uint32_t>(sizeof(observer));
        observer.on_before_render = &OnSessionFrame;

        g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
        g_fakeSetCallbacksCalls = 0;
        g_fakeHostCallbacks = {};
        g_fakeHostCallbacksUser = nullptr;

        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        CHECK(!session.StartWithApi(
            &api,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS,
            &observer,
            &stats,
            &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING);
        CHECK(!session.IsAttached());
        CHECK(g_fakeSetCallbacksCalls == 0);
        CHECK(g_fakeHostCallbacks.on_before_render == nullptr);
        CHECK(g_fakeHostCallbacksUser == nullptr);
    }

    void TestMtaSaModernGameSessionCanStopDuringReadyCallback()
    {
        const MtaSaModernApi api = MakeLifecycleApi();
        MtaSaModernGameSession session;
        SessionObserverStats stats;
        stats.stopSessionOnReady = &session;

        MtaSaModernCallbacks observer{};
        observer.struct_size = static_cast<uint32_t>(sizeof(observer));
        observer.on_engine_ready = &OnSessionReady;

        g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
        g_fakeRejectCallbackRemoval = false;
        g_fakeHostCallbacks = {};
        g_fakeHostCallbacksUser = nullptr;

        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        CHECK(!session.StartWithApi(
            &api,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS,
            &observer,
            &stats,
            &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_HOST_REJECTED);
        CHECK(stats.readyCalls == 1);
        CHECK(stats.readyStopResult == MTA_SAMODERN_OK);
        CHECK(!session.IsAttached());
        CHECK(session.GetState() == MtaSaModernGameSessionState::STOPPED);
        CHECK(g_fakeHostCallbacks.on_frame_begin == nullptr);
        CHECK(g_fakeHostCallbacksUser == nullptr);
    }

    void TestHighLevelConsumerWrapper()
    {
        g_fakeRuntimeState = MTA_SAMODERN_STATE_READY;
        MtaSaModernApi api = MakeLocalPlayerMutationApi();

        MtaSaModernGameApi gameApi;
        MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
        const uint64_t required =
            MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS |
            MTA_SAMODERN_CAP_LOCAL_PLAYER | MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION;

        CHECK(gameApi.BindApi(&api, required, &error));
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);
        CHECK(gameApi.IsAttached());
        CHECK(gameApi.HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER));

        uint32_t runtimeState = MTA_SAMODERN_STATE_FAILED;
        CHECK(gameApi.GetRuntimeState(&runtimeState) == MTA_SAMODERN_OK);
        CHECK(runtimeState == MTA_SAMODERN_STATE_READY);

        MtaSaModernFrameInfo frame{};
        CHECK(gameApi.GetFrameInfo(&frame) == MTA_SAMODERN_OK);
        CHECK(frame.frame_number == 23);
        CHECK(frame.delta_seconds == 0.04);

        g_lastPaused = false;
        CHECK(gameApi.SetWorldPaused(true) == MTA_SAMODERN_OK);
        CHECK(g_lastPaused);

        MtaSaModernEntityHandle playerHandle = MTA_SAMODERN_INVALID_ENTITY;
        CHECK(gameApi.GetLocalPlayerHandle(&playerHandle) == MTA_SAMODERN_OK);
        CHECK(playerHandle == g_testLocalPlayerHandle);

        MtaSaModernEntityState rawState{};
        CHECK(gameApi.GetEntityState(playerHandle, &rawState) == MTA_SAMODERN_OK);
        CHECK(rawState.model_id == 7);
        CHECK(gameApi.GetEntityState(MTA_SAMODERN_INVALID_ENTITY, &rawState) ==
              MTA_SAMODERN_INVALID_HANDLE);

        MtaSaModernEntityState player{};
        CHECK(gameApi.GetLocalPlayerState(&player) == MTA_SAMODERN_OK);
        CHECK(player.kind == MTA_SAMODERN_ENTITY_PED);
        CHECK(player.model_id == 7);
        CHECK(player.transform.position.x == 10.0f);
        CHECK(player.transform.position.y == 20.0f);
        CHECK(player.transform.position.z == 30.0f);
        CHECK(player.velocity.x == 1.0f);
        CHECK(player.health == 87.0f);
        CHECK(player.armour == 25.0f);

        MtaSaModernTransform newTransform{};
        newTransform.position = {100.0f, 200.0f, 300.0f};
        newTransform.rotation = {0.0f, 0.0f, 2.0f};
        CHECK(gameApi.SetEntityTransform(playerHandle, &newTransform) == MTA_SAMODERN_OK);
        CHECK(g_lastTransform.position.x == 100.0f);
        CHECK(g_lastTransform.rotation.z == 2.0f);

        MtaSaModernVec3 newVelocity{4.0f, 5.0f, 6.0f};
        CHECK(gameApi.SetEntityVelocity(playerHandle, &newVelocity) == MTA_SAMODERN_OK);
        CHECK(g_lastVelocity.y == 5.0f);

        CHECK(gameApi.SetEntityHealth(playerHandle, 65.0f, 30.0f) == MTA_SAMODERN_OK);
        CHECK(g_lastHealth == 65.0f);
        CHECK(g_lastArmour == 30.0f);

        CHECK(gameApi.SetEntityVisible(playerHandle, false) == MTA_SAMODERN_OK);
        CHECK(!g_lastVisible);
        CHECK(gameApi.SetEntityUsesCollision(playerHandle, true) == MTA_SAMODERN_OK);
        CHECK(g_lastUsesCollision);

        MtaSaModernApi streamingApi = MakeStreamingApi();
        CHECK(gameApi.BindApi(
            &streamingApi,
            MTA_SAMODERN_CAP_LIFECYCLE |
                MTA_SAMODERN_CAP_FRAME_CALLBACKS |
                MTA_SAMODERN_CAP_STREAMING,
            &error));
        g_lastRequestedModelId = 0;
        g_lastModelRequestFlags = 0;
        CHECK(gameApi.RequestModel(7, MTA_SAMODERN_MODEL_REQUEST_PRIORITY) ==
              MTA_SAMODERN_OK);
        CHECK(g_lastRequestedModelId == 7);
        CHECK(g_lastModelRequestFlags == MTA_SAMODERN_MODEL_REQUEST_PRIORITY);

        int32_t loaded = 0;
        g_testModelLoaded = true;
        CHECK(gameApi.IsModelLoaded(7, &loaded) == MTA_SAMODERN_OK);
        CHECK(loaded == 1);
        g_testModelLoaded = false;
        CHECK(gameApi.IsModelLoaded(7, &loaded) == MTA_SAMODERN_OK);
        CHECK(loaded == 0);

        gameApi.Reset();
        CHECK(!gameApi.IsAttached());
        CHECK(gameApi.GetRuntimeState(&runtimeState) == MTA_SAMODERN_NOT_READY);
    }

    void TestHighLevelWrapperReportsUnsupportedCapability()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        MtaSaModernGameApi gameApi;
        CHECK(gameApi.BindApi(&api, MTA_SAMODERN_CAP_LIFECYCLE, nullptr));

        MtaSaModernEntityState player{};
        CHECK(gameApi.GetLocalPlayerState(&player) == MTA_SAMODERN_UNSUPPORTED);
        CHECK(gameApi.RequestModel(7) == MTA_SAMODERN_UNSUPPORTED);
        int32_t loaded = 0;
        CHECK(gameApi.IsModelLoaded(7, &loaded) == MTA_SAMODERN_UNSUPPORTED);
        MtaSaModernModelReferenceHandle reference = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
        CHECK(gameApi.AcquireModelReference(7, 0, &reference) == MTA_SAMODERN_UNSUPPORTED);
        CHECK(gameApi.ReleaseModelReference(1) == MTA_SAMODERN_UNSUPPORTED);
        CHECK(gameApi.SetLocalPlayerModel(
                  g_testLocalPlayerHandle, 7, 1) == MTA_SAMODERN_UNSUPPORTED);
    }

#if defined(_WIN32) && defined(_WIN64)
    void TestResolvesExportFromCurrentExecutable()
    {
        MtaSaModernApiError   error = MTA_SAMODERN_API_ERROR_NONE;
        const uint64_t        required = MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS;
        const MtaSaModernApi* api = MtaSaModernLoadApiFromModule(nullptr, required, &error);

        CHECK(api != nullptr);
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);
        if (api)
        {
            uint32_t state = MTA_SAMODERN_STATE_FAILED;
            CHECK(api->get_runtime_state(api->context, &state) == MTA_SAMODERN_OK);
            CHECK(state == MTA_SAMODERN_STATE_READY);
        }
    }
#endif
}  // namespace

#if defined(_WIN32) && defined(_WIN64)
/* Export a controlled host entry point from this test executable. */
MTA_SAMODERN_EXPORT const MtaSaModernApi* MTA_SAMODERN_CALL MTA_SaModern_GetApi(uint32_t requestedAbiVersion, uint32_t callerStructSize)
{
    if (requestedAbiVersion != MTA_SAMODERN_ABI_VERSION || callerStructSize < sizeof(MtaSaModernApi))
        return nullptr;
    return &HostApi();
}
#endif

int main()
{
    static_assert(sizeof(MtaSaModernEntityHandle) == 8, "entity handles must remain 64-bit");
    static_assert(sizeof(MtaSaModernModelReferenceHandle) == 8,
                  "model reference handles must remain 64-bit");
    static_assert(sizeof(MtaSaModernVec3) == 12, "vector layout is part of ABI v1");

    TestValidLifecycleTable();
    TestValidLocalPlayerTable();
    TestValidLocalPlayerMutationTable();
    TestValidStreamingTable();
    TestValidModelReferencesTable();
    TestRejectsModelReferencesWithoutReleaseSlot();
    TestRejectsModelReferencesWithoutStreamingSlots();
    TestHighLevelModelReferenceLeases();
    TestLocalPadInputCapability();
    TestControllerConfigCapability();
    TestGameStateCapability();
    TestValidLocalPlayerModelAssignmentTable();
    TestRejectsModelAssignmentWithoutDependencies();
    TestRejectsModelAssignmentWithoutFunction();
    TestHighLevelLocalPlayerModelAssignment();
    TestRejectsStreamingCapabilityWithoutLoadedQuery();
    TestRejectsIncompleteLocalPlayerMutationTable();
    TestRejectsLocalPlayerWithoutStateReader();
    TestNullTable();
    TestRejectsShortTable();
    TestRejectsAbiMismatch();
    TestRejectsMissingCapability();
    TestRejectsClaimedCapabilityWithoutFunctions();
    TestRejectsEntityCapabilityWithoutCompleteSlots();
    TestAcceptsAppendedFutureFields();
    TestAcceptsShortTableWithLifecycleAndFrameOnly();
    TestRejectsTruncatedLocalPlayerMutationTable();
    TestMtaSaModernGameSessionLifecycle();
    TestMtaSaModernGameSessionShutdownCallback();
    TestMtaSaModernGameSessionDetachFailureKeepsSessionAttached();
    TestMtaSaModernGameSessionStopAfterHostIsStopped();
    TestMtaSaModernGameSessionRejectsStoppedHostAndCanRestart();
    TestMtaSaModernGameSessionCanStopDuringReadyCallback();
    TestMtaSaModernGameSessionRejectsUnsupportedRenderObserver();
    TestHighLevelConsumerWrapper();
    TestHighLevelWrapperReportsUnsupportedCapability();

#if defined(_WIN32) && defined(_WIN64)
    TestResolvesExportFromCurrentExecutable();
#else
    MtaSaModernApiError loadError = MTA_SAMODERN_API_ERROR_NONE;
    CHECK(MtaSaModernLoadApiFromModule(nullptr, 0, &loadError) == nullptr);
    CHECK(loadError == MTA_SAMODERN_API_ERROR_PLATFORM_UNSUPPORTED);
#endif

    if (g_failures)
    {
        std::cerr << g_failures << " ABI client test(s) failed\n";
        return 1;
    }

    std::cout << "All sa_modern API client tests passed\n";
    return 0;
}
