#include "MtaSaModernGameApi.h"

MtaSaModernResult MtaSaModernGameApi::GetRuntimeState(uint32_t* stateOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->get_runtime_state)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->get_runtime_state(m_api->context, stateOut);
}

bool MtaSaModernGameApi::AttachFromCurrentProcess(
    uint64_t requiredCapabilities,
    MtaSaModernApiError* errorOut)
{
    Reset();

    MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
    const MtaSaModernApi* api =
        MtaSaModernLoadApiFromModule(nullptr, requiredCapabilities, &error);
    if (!api)
    {
        if (errorOut)
            *errorOut = error;
        return false;
    }

    return BindApi(api, requiredCapabilities, errorOut);
}

bool MtaSaModernGameApi::BindApi(
    const MtaSaModernApi* api,
    uint64_t requiredCapabilities,
    MtaSaModernApiError* errorOut)
{
    Reset();

    const MtaSaModernApiError error =
        MtaSaModernValidateApi(api, requiredCapabilities);
    if (errorOut)
        *errorOut = error;
    if (error != MTA_SAMODERN_API_ERROR_NONE)
        return false;

    m_api = api;
    m_capabilities = api->capabilities;
    return true;
}

void MtaSaModernGameApi::Reset()
{
    m_api = nullptr;
    m_capabilities = 0;
}

bool MtaSaModernGameApi::IsAttached() const
{
    return m_api != nullptr;
}

bool MtaSaModernGameApi::HasCapability(uint64_t capability) const
{
    return m_api && (m_capabilities & capability) == capability;
}

MtaSaModernResult MtaSaModernGameApi::RegisterCallbacks(
    const MtaSaModernCallbacks* callbacks,
    void* user) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->set_callbacks)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->set_callbacks(m_api->context, callbacks, user);
}

MtaSaModernResult MtaSaModernGameApi::GetFrameInfo(
    MtaSaModernFrameInfo* frameOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_FRAME_CALLBACKS) || !m_api->get_frame_info)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!frameOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;

    frameOut->struct_size = static_cast<uint32_t>(sizeof(*frameOut));
    return m_api->get_frame_info(m_api->context, frameOut);
}

MtaSaModernResult MtaSaModernGameApi::GetLocalPadState(
    MtaSaModernControllerState* stateOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) || !m_api->get_local_pad_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *stateOut = {};
    return m_api->get_local_pad_state(m_api->context, stateOut);
}

MtaSaModernResult MtaSaModernGameApi::SetLocalPadState(
    const MtaSaModernControllerState* state) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) || !m_api->set_local_pad_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    return m_api->set_local_pad_state(m_api->context, state);
}

MtaSaModernResult MtaSaModernGameApi::SetLocalPadPreviousState(
    const MtaSaModernControllerState* state) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) ||
        !m_api->set_local_pad_previous_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    return m_api->set_local_pad_previous_state(m_api->context, state);
}

MtaSaModernResult MtaSaModernGameApi::SetLocalPadHornState(bool active) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) ||
        !m_api->set_local_pad_horn_state)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->set_local_pad_horn_state(m_api->context, active ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameApi::GetControllerKey(
    uint32_t action, uint32_t controllerType, int32_t* keyOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_CONTROLLER_CONFIG) || !m_api->get_controller_key)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!keyOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *keyOut = 0;
    return m_api->get_controller_key(m_api->context, action, controllerType, keyOut);
}

MtaSaModernResult MtaSaModernGameApi::GetGameState(uint32_t* flagsOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_GAME_STATE) || !m_api->get_game_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!flagsOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *flagsOut = 0;
    return m_api->get_game_state(m_api->context, flagsOut);
}

MtaSaModernResult MtaSaModernGameApi::SetWorldPaused(bool paused) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->set_world_paused)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->set_world_paused(m_api->context, paused ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameApi::GetLocalPlayerHandle(
    MtaSaModernEntityHandle* entityOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER) || !m_api->get_local_player)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!entityOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;

    *entityOut = MTA_SAMODERN_INVALID_ENTITY;
    return m_api->get_local_player(m_api->context, entityOut);
}

MtaSaModernResult MtaSaModernGameApi::GetEntityState(
    MtaSaModernEntityHandle entity,
    MtaSaModernEntityState* stateOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER) &&
        !HasCapability(MTA_SAMODERN_CAP_REMOTE_ENTITIES))
        return MTA_SAMODERN_UNSUPPORTED;
    if (!m_api->get_entity_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;

    stateOut->struct_size = static_cast<uint32_t>(sizeof(*stateOut));
    return m_api->get_entity_state(m_api->context, entity, stateOut);
}

MtaSaModernResult MtaSaModernGameApi::SetEntityTransform(
    MtaSaModernEntityHandle entity,
    const MtaSaModernTransform* transform) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) &&
        !HasCapability(MTA_SAMODERN_CAP_REMOTE_ENTITIES))
        return MTA_SAMODERN_UNSUPPORTED;
    if (!m_api->set_entity_transform)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!transform)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_transform(m_api->context, entity, transform);
}

MtaSaModernResult MtaSaModernGameApi::SetEntityVelocity(
    MtaSaModernEntityHandle entity,
    const MtaSaModernVec3* velocity) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) &&
        !HasCapability(MTA_SAMODERN_CAP_REMOTE_ENTITIES))
        return MTA_SAMODERN_UNSUPPORTED;
    if (!m_api->set_entity_velocity)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!velocity)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_velocity(m_api->context, entity, velocity);
}

MtaSaModernResult MtaSaModernGameApi::SetEntityHealth(
    MtaSaModernEntityHandle entity,
    float health,
    float armour) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) &&
        !HasCapability(MTA_SAMODERN_CAP_REMOTE_ENTITIES))
        return MTA_SAMODERN_UNSUPPORTED;
    if (!m_api->set_entity_health)
        return MTA_SAMODERN_UNSUPPORTED;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_health(m_api->context, entity, health, armour);
}

MtaSaModernResult MtaSaModernGameApi::SetEntityVisible(
    MtaSaModernEntityHandle entity,
    bool visible) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) &&
        !HasCapability(MTA_SAMODERN_CAP_REMOTE_ENTITIES))
        return MTA_SAMODERN_UNSUPPORTED;
    if (!m_api->set_entity_visible)
        return MTA_SAMODERN_UNSUPPORTED;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_visible(m_api->context, entity, visible ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameApi::SetEntityUsesCollision(
    MtaSaModernEntityHandle entity,
    bool enabled) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) &&
        !HasCapability(MTA_SAMODERN_CAP_REMOTE_ENTITIES))
        return MTA_SAMODERN_UNSUPPORTED;
    if (!m_api->set_entity_uses_collision)
        return MTA_SAMODERN_UNSUPPORTED;
    if (entity == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_uses_collision(m_api->context, entity, enabled ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameApi::RequestModel(
    uint32_t modelId,
    uint32_t flags) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_STREAMING) || !m_api->request_model)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->request_model(m_api->context, modelId, flags);
}

MtaSaModernResult MtaSaModernGameApi::IsModelLoaded(
    uint32_t modelId,
    int32_t* loadedOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_STREAMING) || !m_api->is_model_loaded)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!loadedOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;

    *loadedOut = 0;
    return m_api->is_model_loaded(m_api->context, modelId, loadedOut);
}

MtaSaModernResult MtaSaModernGameApi::AcquireModelReference(
    uint32_t modelId,
    uint32_t flags,
    MtaSaModernModelReferenceHandle* referenceOut) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_MODEL_REFERENCES) ||
        !m_api->acquire_model_reference)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!referenceOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;

    *referenceOut = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
    return m_api->acquire_model_reference(
        m_api->context, modelId, flags, referenceOut);
}

MtaSaModernResult MtaSaModernGameApi::ReleaseModelReference(
    MtaSaModernModelReferenceHandle reference) const
{
    if (!m_api)
        return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_MODEL_REFERENCES) ||
        !m_api->release_model_reference)
        return MTA_SAMODERN_UNSUPPORTED;
    if (reference == MTA_SAMODERN_INVALID_MODEL_REFERENCE)
        return MTA_SAMODERN_INVALID_HANDLE;

    return m_api->release_model_reference(m_api->context, reference);
}

MtaSaModernResult MtaSaModernGameApi::SetLocalPlayerModel(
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

    return m_api->set_local_player_model(
        m_api->context, player, modelId, modelReference);
}

MtaSaModernResult MtaSaModernGameApi::GetLocalPlayerState(
    MtaSaModernEntityState* stateOut) const
{
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;

    MtaSaModernEntityHandle localPlayer = MTA_SAMODERN_INVALID_ENTITY;
    const MtaSaModernResult getPlayerResult = GetLocalPlayerHandle(&localPlayer);
    if (getPlayerResult != MTA_SAMODERN_OK)
        return getPlayerResult;
    if (localPlayer == MTA_SAMODERN_INVALID_ENTITY)
        return MTA_SAMODERN_NOT_READY;

    return GetEntityState(localPlayer, stateOut);
}
