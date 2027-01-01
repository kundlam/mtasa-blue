#include "MtaSaModernGameModuleClient.h"

#include <cstdint>
#include <cstddef>

namespace
{
bool HasModuleApiField(
    const MtaSaModernGameModuleApi& api, size_t offset, size_t fieldSize)
{
    return api.struct_size >= offset + fieldSize;
}
#define MTA_SAMODERN_MODULE_HAS_FIELD(api, field) \
    HasModuleApiField(api, offsetof(MtaSaModernGameModuleApi, field), sizeof((api).field))
}

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#endif


bool MtaSaModernGameModuleClient::BindApi(
    const MtaSaModernGameModuleApi* api,
    uint64_t requiredCapabilities,
    MtaSaModernGameModuleApiError* errorOut)
{
    Reset();
    MtaSaModernGameModuleApiError error = MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE;

    if (!api)
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_NULL_TABLE;
    else if ((requiredCapabilities & MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK) &&
             (requiredCapabilities & (MTA_SAMODERN_CAP_LIFECYCLE |
                                      MTA_SAMODERN_CAP_FRAME_CALLBACKS)) !=
                 (MTA_SAMODERN_CAP_LIFECYCLE |
                  MTA_SAMODERN_CAP_FRAME_CALLBACKS))
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_CAPABILITY_MISSING;
    else if (api->struct_size <
             offsetof(MtaSaModernGameModuleApi, get_runtime_state) +
                 sizeof(api->get_runtime_state))
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_STRUCT_TOO_SMALL;
    else if (api->abi_version != MTA_SAMODERN_GAME_MODULE_ABI_VERSION)
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_ABI_MISMATCH;
    else if ((api->capabilities & requiredCapabilities) != requiredCapabilities)
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_CAPABILITY_MISSING;

    if (error == MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE)
    {
        bool entriesPresent = true;
        if (requiredCapabilities & MTA_SAMODERN_CAP_LIFECYCLE)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, start) && api->start &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, stop) && api->stop &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, get_state) && api->get_state &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_paused) && api->set_paused &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, get_runtime_state) && api->get_runtime_state;
        if (requiredCapabilities & MTA_SAMODERN_CAP_FRAME_CALLBACKS)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, get_frame_info) && api->get_frame_info;
        if (requiredCapabilities & MTA_SAMODERN_CAP_LOCAL_PLAYER)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, get_local_player) && api->get_local_player &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, get_entity_state) && api->get_entity_state;
        if (requiredCapabilities & MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_entity_transform) && api->set_entity_transform &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_entity_velocity) && api->set_entity_velocity &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_entity_health) && api->set_entity_health &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_entity_visible) && api->set_entity_visible &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_entity_uses_collision) && api->set_entity_uses_collision;
        if (requiredCapabilities & MTA_SAMODERN_CAP_STREAMING)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, request_model) && api->request_model &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, is_model_loaded) && api->is_model_loaded;
        if (requiredCapabilities & MTA_SAMODERN_CAP_MODEL_REFERENCES)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, acquire_model_reference) && api->acquire_model_reference &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, release_model_reference) && api->release_model_reference;
        if (requiredCapabilities & MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_local_player_model) && api->set_local_player_model;
        if (requiredCapabilities & MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_callbacks) && api->set_callbacks;
        if (requiredCapabilities & MTA_SAMODERN_CAP_LOCAL_PAD_INPUT)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, get_local_pad_state) && api->get_local_pad_state &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_local_pad_state) && api->set_local_pad_state &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_local_pad_previous_state) && api->set_local_pad_previous_state &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, set_local_pad_horn_state) && api->set_local_pad_horn_state;

        if (requiredCapabilities & MTA_SAMODERN_CAP_CONTROLLER_CONFIG)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, get_controller_key) && api->get_controller_key;

        if (requiredCapabilities & MTA_SAMODERN_CAP_GAME_STATE)
            entriesPresent = entriesPresent &&
                MTA_SAMODERN_MODULE_HAS_FIELD(*api, get_game_state) && api->get_game_state;

        if (!entriesPresent)
            error = MTA_SAMODERN_GAME_MODULE_API_ERROR_ENTRY_POINT_MISSING;
    }

    if (errorOut)
        *errorOut = error;
    if (error != MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE)
        return false;

    m_api = api;
    m_capabilities = api->capabilities;
    return true;
}

bool MtaSaModernGameModuleClient::BindFromModule(
    void* moduleHandle,
    uint64_t requiredCapabilities,
    MtaSaModernGameModuleApiError* errorOut)
{
    Reset();
#if defined(_WIN32)
    if (!moduleHandle)
    {
        if (errorOut)
            *errorOut = MTA_SAMODERN_GAME_MODULE_API_ERROR_NULL_TABLE;
        return false;
    }

    const auto getApi = reinterpret_cast<MtaSaModernGameModuleGetApiFn>(
        GetProcAddress(static_cast<HMODULE>(moduleHandle), MTA_SAMODERN_GAME_MODULE_GET_API_SYMBOL));
    if (!getApi)
    {
        if (errorOut)
            *errorOut = MTA_SAMODERN_GAME_MODULE_API_ERROR_ENTRY_POINT_MISSING;
        return false;
    }

    const MtaSaModernGameModuleApi* api = getApi(
        MTA_SAMODERN_GAME_MODULE_ABI_VERSION,
        static_cast<uint32_t>(sizeof(MtaSaModernGameModuleApi)));
    if (!api)
    {
        if (errorOut)
            *errorOut = MTA_SAMODERN_GAME_MODULE_API_ERROR_NULL_TABLE;
        return false;
    }

    return BindApi(api, requiredCapabilities, errorOut);
#else
    (void)moduleHandle;
    (void)requiredCapabilities;
    if (errorOut)
        *errorOut = MTA_SAMODERN_GAME_MODULE_API_ERROR_ENTRY_POINT_MISSING;
    return false;
#endif
}

void MtaSaModernGameModuleClient::Reset()
{
    m_api = nullptr;
    m_capabilities = 0;
}

bool MtaSaModernGameModuleClient::IsBound() const
{
    return m_api != nullptr;
}

bool MtaSaModernGameModuleClient::HasCapability(uint64_t capability) const
{
    return m_api && (m_capabilities & capability) == capability;
}

const MtaSaModernGameModuleApi* MtaSaModernGameModuleClient::GetApi() const
{
    return m_api;
}

MtaSaModernResult MtaSaModernGameModuleClient::Start(uint32_t* errorOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->start)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->start(errorOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::Stop() const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->stop)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->stop();
}

uint32_t MtaSaModernGameModuleClient::GetState() const
{
    if (!m_api || !HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->get_state)
        return UINT32_MAX;
    return m_api->get_state();
}

MtaSaModernResult MtaSaModernGameModuleClient::GetRuntimeState(uint32_t* stateOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->get_runtime_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *stateOut = UINT32_MAX;
    return m_api->get_runtime_state(stateOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetControllerKey(
    uint32_t action, uint32_t controllerType, int32_t* keyOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_CONTROLLER_CONFIG) || !m_api->get_controller_key)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!keyOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *keyOut = 0;
    return m_api->get_controller_key(action, controllerType, keyOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetGameState(uint32_t* flagsOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_GAME_STATE) || !m_api->get_game_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!flagsOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *flagsOut = 0;
    return m_api->get_game_state(flagsOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetLocalPadState(
    MtaSaModernControllerState* stateOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) || !m_api->get_local_pad_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *stateOut = {};
    return m_api->get_local_pad_state(stateOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetLocalPadState(
    const MtaSaModernControllerState* state) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) || !m_api->set_local_pad_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    return m_api->set_local_pad_state(state);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetLocalPadPreviousState(
    const MtaSaModernControllerState* state) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) ||
        !m_api->set_local_pad_previous_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    return m_api->set_local_pad_previous_state(state);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetLocalPadHornState(bool active) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) ||
        !m_api->set_local_pad_horn_state)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->set_local_pad_horn_state(active ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetCallbacks(
    const MtaSaModernCallbacks* callbacks,
    void* user) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK) || !m_api->set_callbacks)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->set_callbacks(callbacks, user);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetPaused(bool paused) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->set_paused)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->set_paused(paused ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetFrameInfo(MtaSaModernFrameInfo* frameOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_FRAME_CALLBACKS) || !m_api->get_frame_info)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!frameOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    frameOut->struct_size = static_cast<uint32_t>(sizeof(*frameOut));
    return m_api->get_frame_info(frameOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetLocalPlayer(MtaSaModernEntityHandle* entityOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER) || !m_api->get_local_player)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!entityOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *entityOut = MTA_SAMODERN_INVALID_ENTITY;
    return m_api->get_local_player(entityOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetEntityState(
    MtaSaModernEntityHandle entity, MtaSaModernEntityState* stateOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER) || !m_api->get_entity_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    stateOut->struct_size = static_cast<uint32_t>(sizeof(*stateOut));
    return m_api->get_entity_state(entity, stateOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetEntityTransform(
    MtaSaModernEntityHandle entity, const MtaSaModernTransform* transform) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) || !m_api->set_entity_transform)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!transform)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_transform(entity, transform);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetEntityVelocity(
    MtaSaModernEntityHandle entity, const MtaSaModernVec3* velocity) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) || !m_api->set_entity_velocity)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!velocity)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_velocity(entity, velocity);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetEntityHealth(
    MtaSaModernEntityHandle entity, float health, float armour) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) || !m_api->set_entity_health)
        return MTA_SAMODERN_UNSUPPORTED;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_health(entity, health, armour);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetEntityVisible(
    MtaSaModernEntityHandle entity, bool visible) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) || !m_api->set_entity_visible)
        return MTA_SAMODERN_UNSUPPORTED;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_visible(entity, visible ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetEntityUsesCollision(
    MtaSaModernEntityHandle entity, bool enabled) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) || !m_api->set_entity_uses_collision)
        return MTA_SAMODERN_UNSUPPORTED;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_uses_collision(entity, enabled ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetLocalPlayerModel(
    MtaSaModernEntityHandle player,
    uint32_t modelId,
    MtaSaModernModelReferenceHandle modelReference) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT) ||
        !m_api->set_local_player_model)
        return MTA_SAMODERN_UNSUPPORTED;
    if (player == MTA_SAMODERN_INVALID_ENTITY ||
        modelReference == MTA_SAMODERN_INVALID_MODEL_REFERENCE)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_local_player_model(player, modelId, modelReference);
}

MtaSaModernResult MtaSaModernGameModuleClient::RequestModel(uint32_t modelId, uint32_t flags) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_STREAMING) || !m_api->request_model)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->request_model(modelId, flags);
}

MtaSaModernResult MtaSaModernGameModuleClient::IsModelLoaded(uint32_t modelId, int32_t* loadedOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_STREAMING) || !m_api->is_model_loaded)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!loadedOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *loadedOut = 0;
    return m_api->is_model_loaded(modelId, loadedOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::AcquireModelReference(
    uint32_t modelId, uint32_t flags, MtaSaModernModelReferenceHandle* referenceOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_MODEL_REFERENCES) || !m_api->acquire_model_reference)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!referenceOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *referenceOut = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
    return m_api->acquire_model_reference(modelId, flags, referenceOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::ReleaseModelReference(
    MtaSaModernModelReferenceHandle reference) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_MODEL_REFERENCES) || !m_api->release_model_reference)
        return MTA_SAMODERN_UNSUPPORTED;
    if (reference == MTA_SAMODERN_INVALID_MODEL_REFERENCE)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->release_model_reference(reference);
}

#undef MTA_SAMODERN_MODULE_HAS_FIELD
