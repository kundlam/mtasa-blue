#include "MtaSaModernGameModuleClient.h"

#include <cstddef>
#include <cstdint>

namespace
{
template <typename T>
bool HasField(const MtaSaModernGameModuleApi* api, size_t offset, T MtaSaModernGameModuleApi::*)
{
    return api && api->struct_size >= offset + sizeof(T);
}
}

bool MtaSaModernGameModuleClient::BindApi(
    const MtaSaModernGameModuleApi* api,
    uint64_t requiredCapabilities,
    MtaSaModernGameModuleApiError* errorOut)
{
    Reset();
    MtaSaModernGameModuleApiError error = MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE;

    constexpr size_t headerSize =
        offsetof(MtaSaModernGameModuleApi, capabilities) + sizeof(uint64_t);
    if (!api)
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_NULL_TABLE;
    else if (api->struct_size < headerSize)
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_STRUCT_TOO_SMALL;
    else if (api->abi_version != MTA_SAMODERN_GAME_MODULE_ABI_VERSION)
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_ABI_MISMATCH;
    else if ((api->capabilities & requiredCapabilities) != requiredCapabilities)
        error = MTA_SAMODERN_GAME_MODULE_API_ERROR_CAPABILITY_MISSING;

    if (error == MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE)
    {
        const auto has = [api](size_t offset, size_t size) {
            return api->struct_size >= offset + size;
        };
        const auto present = [api, &has](size_t offset, size_t size, bool nonNull) {
            return has(offset, size) && nonNull;
        };

        bool entriesPresent = true;
        if (requiredCapabilities & MTA_SAMODERN_CAP_LIFECYCLE)
            entriesPresent = entriesPresent &&
                present(offsetof(MtaSaModernGameModuleApi, start), sizeof(api->start), api->start) &&
                present(offsetof(MtaSaModernGameModuleApi, stop), sizeof(api->stop), api->stop) &&
                present(offsetof(MtaSaModernGameModuleApi, get_state), sizeof(api->get_state), api->get_state) &&
                present(offsetof(MtaSaModernGameModuleApi, set_paused), sizeof(api->set_paused), api->set_paused);
        if (requiredCapabilities & MTA_SAMODERN_CAP_FRAME_CALLBACKS)
            entriesPresent = entriesPresent &&
                present(offsetof(MtaSaModernGameModuleApi, get_frame_info), sizeof(api->get_frame_info), api->get_frame_info);
        if (requiredCapabilities & MTA_SAMODERN_CAP_LOCAL_PLAYER)
            entriesPresent = entriesPresent &&
                present(offsetof(MtaSaModernGameModuleApi, get_local_player), sizeof(api->get_local_player), api->get_local_player) &&
                present(offsetof(MtaSaModernGameModuleApi, get_entity_state), sizeof(api->get_entity_state), api->get_entity_state);
        if (requiredCapabilities & MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION)
            entriesPresent = entriesPresent &&
                present(offsetof(MtaSaModernGameModuleApi, set_entity_transform), sizeof(api->set_entity_transform), api->set_entity_transform) &&
                present(offsetof(MtaSaModernGameModuleApi, set_entity_velocity), sizeof(api->set_entity_velocity), api->set_entity_velocity) &&
                present(offsetof(MtaSaModernGameModuleApi, set_entity_health), sizeof(api->set_entity_health), api->set_entity_health) &&
                present(offsetof(MtaSaModernGameModuleApi, set_entity_visible), sizeof(api->set_entity_visible), api->set_entity_visible) &&
                present(offsetof(MtaSaModernGameModuleApi, set_entity_uses_collision), sizeof(api->set_entity_uses_collision), api->set_entity_uses_collision);
        if (requiredCapabilities & MTA_SAMODERN_CAP_STREAMING)
            entriesPresent = entriesPresent &&
                present(offsetof(MtaSaModernGameModuleApi, request_model), sizeof(api->request_model), api->request_model) &&
                present(offsetof(MtaSaModernGameModuleApi, is_model_loaded), sizeof(api->is_model_loaded), api->is_model_loaded);
        if (requiredCapabilities & MTA_SAMODERN_CAP_MODEL_REFERENCES)
            entriesPresent = entriesPresent &&
                present(offsetof(MtaSaModernGameModuleApi, acquire_model_reference), sizeof(api->acquire_model_reference), api->acquire_model_reference) &&
                present(offsetof(MtaSaModernGameModuleApi, release_model_reference), sizeof(api->release_model_reference), api->release_model_reference);
        if (requiredCapabilities & MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT)
            entriesPresent = entriesPresent &&
                present(offsetof(MtaSaModernGameModuleApi, set_local_player_model), sizeof(api->set_local_player_model), api->set_local_player_model);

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

void MtaSaModernGameModuleClient::Reset()
{
    m_api = nullptr;
    m_capabilities = 0;
}

bool MtaSaModernGameModuleClient::IsBound() const { return m_api != nullptr; }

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
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!m_api->start) return MTA_SAMODERN_UNSUPPORTED;
    return m_api->start(errorOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::Stop() const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!m_api->stop) return MTA_SAMODERN_UNSUPPORTED;
    return m_api->stop();
}

uint32_t MtaSaModernGameModuleClient::GetState() const
{
    if (!m_api || !m_api->get_state) return UINT32_MAX;
    return m_api->get_state();
}

MtaSaModernResult MtaSaModernGameModuleClient::SetPaused(bool paused) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LIFECYCLE) || !m_api->set_paused)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->set_paused(paused ? 1 : 0);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetFrameInfo(MtaSaModernFrameInfo* frameOut) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_FRAME_CALLBACKS) || !m_api->get_frame_info)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!frameOut) return MTA_SAMODERN_INVALID_ARGUMENT;
    frameOut->struct_size = static_cast<uint32_t>(sizeof(*frameOut));
    return m_api->get_frame_info(frameOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetLocalPlayer(MtaSaModernEntityHandle* entityOut) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER) || !m_api->get_local_player)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!entityOut) return MTA_SAMODERN_INVALID_ARGUMENT;
    *entityOut = MTA_SAMODERN_INVALID_ENTITY;
    return m_api->get_local_player(entityOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::GetEntityState(
    MtaSaModernEntityHandle entity, MtaSaModernEntityState* stateOut) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER) || !m_api->get_entity_state)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!stateOut) return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity == MTA_SAMODERN_INVALID_ENTITY) return MTA_SAMODERN_INVALID_HANDLE;
    stateOut->struct_size = static_cast<uint32_t>(sizeof(*stateOut));
    return m_api->get_entity_state(entity, stateOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetEntityTransform(
    MtaSaModernEntityHandle entity, const MtaSaModernTransform* transform) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) || !m_api->set_entity_transform)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!transform) return MTA_SAMODERN_INVALID_ARGUMENT;
    if (entity == MTA_SAMODERN_INVALID_ENTITY) return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_transform(entity, transform);
}

MtaSaModernResult MtaSaModernGameModuleClient::SetEntityHealth(
    MtaSaModernEntityHandle entity, float health, float armour) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) || !m_api->set_entity_health)
        return MTA_SAMODERN_UNSUPPORTED;
    if (entity == MTA_SAMODERN_INVALID_ENTITY) return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->set_entity_health(entity, health, armour);
}

MtaSaModernResult MtaSaModernGameModuleClient::RequestModel(uint32_t modelId, uint32_t flags) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_STREAMING) || !m_api->request_model)
        return MTA_SAMODERN_UNSUPPORTED;
    return m_api->request_model(modelId, flags);
}

MtaSaModernResult MtaSaModernGameModuleClient::IsModelLoaded(uint32_t modelId, int32_t* loadedOut) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_STREAMING) || !m_api->is_model_loaded)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!loadedOut) return MTA_SAMODERN_INVALID_ARGUMENT;
    *loadedOut = 0;
    return m_api->is_model_loaded(modelId, loadedOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::AcquireModelReference(
    uint32_t modelId, uint32_t flags, MtaSaModernModelReferenceHandle* referenceOut) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_MODEL_REFERENCES) || !m_api->acquire_model_reference)
        return MTA_SAMODERN_UNSUPPORTED;
    if (!referenceOut) return MTA_SAMODERN_INVALID_ARGUMENT;
    *referenceOut = MTA_SAMODERN_INVALID_MODEL_REFERENCE;
    return m_api->acquire_model_reference(modelId, flags, referenceOut);
}

MtaSaModernResult MtaSaModernGameModuleClient::ReleaseModelReference(
    MtaSaModernModelReferenceHandle reference) const
{
    if (!m_api) return MTA_SAMODERN_NOT_READY;
    if (!HasCapability(MTA_SAMODERN_CAP_MODEL_REFERENCES) || !m_api->release_model_reference)
        return MTA_SAMODERN_UNSUPPORTED;
    if (reference == MTA_SAMODERN_INVALID_MODEL_REFERENCE) return MTA_SAMODERN_INVALID_HANDLE;
    return m_api->release_model_reference(reference);
}
