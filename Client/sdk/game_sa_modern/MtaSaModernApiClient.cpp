#include "MtaSaModernApiClient.h"

#include <stddef.h>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#endif

namespace
{
    bool HasCapability(const MtaSaModernApi& api, uint64_t capability)
    {
        return (api.capabilities & capability) != 0;
    }

    bool HasAllCapabilities(const MtaSaModernApi& api, uint64_t capabilities)
    {
        return (api.capabilities & capabilities) == capabilities;
    }

    bool HasApiField(const MtaSaModernApi& api, size_t offset, size_t fieldSize)
    {
        return api.struct_size >= offset + fieldSize;
    }

#define MTA_SAMODERN_HAS_FIELD(api, field) \
    HasApiField(api, offsetof(MtaSaModernApi, field), sizeof((api).field))

    MtaSaModernApiError CheckClaimedCapabilityEntries(const MtaSaModernApi& api)
    {
        if (HasCapability(api, MTA_SAMODERN_CAP_LIFECYCLE) &&
            (!MTA_SAMODERN_HAS_FIELD(api, get_runtime_state) || !api.get_runtime_state ||
             !MTA_SAMODERN_HAS_FIELD(api, set_callbacks) || !api.set_callbacks ||
             !MTA_SAMODERN_HAS_FIELD(api, set_world_paused) || !api.set_world_paused))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_FRAME_CALLBACKS) &&
            (!MTA_SAMODERN_HAS_FIELD(api, set_callbacks) || !api.set_callbacks ||
             !MTA_SAMODERN_HAS_FIELD(api, get_frame_info) || !api.get_frame_info))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_LOCAL_PLAYER) &&
            (!MTA_SAMODERN_HAS_FIELD(api, get_local_player) || !api.get_local_player ||
             !MTA_SAMODERN_HAS_FIELD(api, get_entity_state) || !api.get_entity_state))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_LOCAL_PLAYER_MUTATION) &&
            (!MTA_SAMODERN_HAS_FIELD(api, get_local_player) || !api.get_local_player ||
             !MTA_SAMODERN_HAS_FIELD(api, get_entity_state) || !api.get_entity_state ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_transform) || !api.set_entity_transform ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_velocity) || !api.set_entity_velocity ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_health) || !api.set_entity_health ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_visible) || !api.set_entity_visible ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_uses_collision) || !api.set_entity_uses_collision))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_REMOTE_ENTITIES) &&
            (!MTA_SAMODERN_HAS_FIELD(api, create_entity) || !api.create_entity ||
             !MTA_SAMODERN_HAS_FIELD(api, destroy_entity) || !api.destroy_entity ||
             !MTA_SAMODERN_HAS_FIELD(api, get_entity_state) || !api.get_entity_state ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_transform) || !api.set_entity_transform ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_velocity) || !api.set_entity_velocity ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_health) || !api.set_entity_health ||
             !MTA_SAMODERN_HAS_FIELD(api, set_entity_visible) || !api.set_entity_visible))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_STREAMING) &&
            (!MTA_SAMODERN_HAS_FIELD(api, request_model) || !api.request_model ||
             !MTA_SAMODERN_HAS_FIELD(api, is_model_loaded) || !api.is_model_loaded))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_REMOTE_INPUT) &&
            (!MTA_SAMODERN_HAS_FIELD(api, set_remote_input) || !api.set_remote_input))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;
        if (HasCapability(api, MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK) &&
            (!HasCapability(api, MTA_SAMODERN_CAP_LIFECYCLE) ||
             !HasCapability(api, MTA_SAMODERN_CAP_FRAME_CALLBACKS)))
            return MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK) &&
            (!MTA_SAMODERN_HAS_FIELD(api, set_callbacks) || !api.set_callbacks))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_LOCAL_PAD_INPUT) &&
            (!MTA_SAMODERN_HAS_FIELD(api, get_local_pad_state) || !api.get_local_pad_state ||
             !MTA_SAMODERN_HAS_FIELD(api, set_local_pad_state) || !api.set_local_pad_state ||
             !MTA_SAMODERN_HAS_FIELD(api, set_local_pad_previous_state) || !api.set_local_pad_previous_state ||
             !MTA_SAMODERN_HAS_FIELD(api, set_local_pad_horn_state) || !api.set_local_pad_horn_state))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_CONTROLLER_CONFIG) &&
            (!MTA_SAMODERN_HAS_FIELD(api, get_controller_key) || !api.get_controller_key))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;
        if (HasCapability(api, MTA_SAMODERN_CAP_GAME_STATE) &&
            (!MTA_SAMODERN_HAS_FIELD(api, get_game_state) || !api.get_game_state))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_MODEL_REFERENCES) &&
            (!MTA_SAMODERN_HAS_FIELD(api, request_model) || !api.request_model ||
             !MTA_SAMODERN_HAS_FIELD(api, is_model_loaded) || !api.is_model_loaded ||
             !MTA_SAMODERN_HAS_FIELD(api, acquire_model_reference) || !api.acquire_model_reference ||
             !MTA_SAMODERN_HAS_FIELD(api, release_model_reference) || !api.release_model_reference))
            return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;

        if (HasCapability(api, MTA_SAMODERN_CAP_LOCAL_PLAYER_MODEL_ASSIGNMENT)) {
            if (!HasCapability(api, MTA_SAMODERN_CAP_LOCAL_PLAYER) ||
                !HasCapability(api, MTA_SAMODERN_CAP_STREAMING) ||
                !HasCapability(api, MTA_SAMODERN_CAP_MODEL_REFERENCES))
                return MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING;
            if (!MTA_SAMODERN_HAS_FIELD(api, set_local_player_model) ||
                !api.set_local_player_model)
                return MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING;
        }



        return MTA_SAMODERN_API_ERROR_NONE;
    }

#undef MTA_SAMODERN_HAS_FIELD

    void SetError(MtaSaModernApiError* errorOut, MtaSaModernApiError error)
    {
        if (errorOut)
            *errorOut = error;
    }
}  // namespace

MtaSaModernApiError MtaSaModernValidateApi(const MtaSaModernApi* api, uint64_t requiredCapabilities)
{
    if (!api)
        return MTA_SAMODERN_API_ERROR_NULL_TABLE;

    /* Check the size before reading any field beyond struct_size. */
    const size_t minimumHeaderSize = offsetof(MtaSaModernApi, context) + sizeof(api->context);
    if (api->struct_size < minimumHeaderSize)
        return MTA_SAMODERN_API_ERROR_STRUCT_TOO_SMALL;

    if (api->abi_version != MTA_SAMODERN_ABI_VERSION)
        return MTA_SAMODERN_API_ERROR_ABI_MISMATCH;

    if (!HasAllCapabilities(*api, requiredCapabilities))
        return MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING;

    /* A v1 table must not claim capabilities without implementing their slots. */
    const MtaSaModernApiError entriesError = CheckClaimedCapabilityEntries(*api);
    if (entriesError != MTA_SAMODERN_API_ERROR_NONE)
        return entriesError;

    return MTA_SAMODERN_API_ERROR_NONE;
}

const char* MtaSaModernApiErrorString(MtaSaModernApiError error)
{
    switch (error)
    {
        case MTA_SAMODERN_API_ERROR_NONE:
            return "success";
        case MTA_SAMODERN_API_ERROR_NULL_TABLE:
            return "host returned a null API table";
        case MTA_SAMODERN_API_ERROR_STRUCT_TOO_SMALL:
            return "host API table is smaller than the v1 contract";
        case MTA_SAMODERN_API_ERROR_ABI_MISMATCH:
            return "host API ABI version is incompatible";
        case MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING:
            return "host does not provide a required capability";
        case MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING:
            return "host claims a capability but omits a required function";
        case MTA_SAMODERN_API_ERROR_EXPORT_NOT_FOUND:
            return "MTA_SaModern_GetApi export was not found";
        case MTA_SAMODERN_API_ERROR_HOST_REJECTED:
            return "host rejected the requested ABI version";
        case MTA_SAMODERN_API_ERROR_PLATFORM_UNSUPPORTED:
            return "module lookup is supported only on Windows x64";
        default:
            return "unknown sa_modern API error";
    }
}

const MtaSaModernApi* MtaSaModernLoadApiFromModule(void* hostModule, uint64_t requiredCapabilities, MtaSaModernApiError* errorOut)
{
#if defined(_WIN32) && defined(_WIN64)
    HMODULE module = static_cast<HMODULE>(hostModule);
    if (!module)
        module = GetModuleHandleW(nullptr);

    if (!module)
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_EXPORT_NOT_FOUND);
        return nullptr;
    }

    const auto getApi = reinterpret_cast<MtaSaModernGetApiFn>(GetProcAddress(module, MTA_SAMODERN_GET_API_SYMBOL));
    if (!getApi)
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_EXPORT_NOT_FOUND);
        return nullptr;
    }

    const MtaSaModernApi* api = getApi(MTA_SAMODERN_ABI_VERSION, sizeof(MtaSaModernApi));
    if (!api)
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
        return nullptr;
    }

    const MtaSaModernApiError validationError = MtaSaModernValidateApi(api, requiredCapabilities);
    SetError(errorOut, validationError);
    return validationError == MTA_SAMODERN_API_ERROR_NONE ? api : nullptr;
#else
    (void)hostModule;
    (void)requiredCapabilities;
    SetError(errorOut, MTA_SAMODERN_API_ERROR_PLATFORM_UNSUPPORTED);
    return nullptr;
#endif
}
