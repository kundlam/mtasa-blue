#include "MtaSaModernApi.h"
#include "MtaSaModernGameModuleApi.h"

#include <cstddef>
#include <cstdint>

extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_Start(uint32_t* errorOut);
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_Stop();
extern "C" uint32_t MTA_SAMODERN_CALL MtaSaModernGame_GetState();
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_SetPaused(int32_t paused);
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_GetFrameInfo(MtaSaModernFrameInfo* frameOut);

int main()
{
    const MtaSaModernGameModuleApi* api = MtaSaModernGame_GetApi(
        MTA_SAMODERN_GAME_MODULE_ABI_VERSION,
        static_cast<uint32_t>(sizeof(MtaSaModernGameModuleApi)));
    if (!api)
        return 1;
    if (api->struct_size != sizeof(MtaSaModernGameModuleApi) ||
        api->abi_version != MTA_SAMODERN_GAME_MODULE_ABI_VERSION)
        return 2;
    if (!api->start || !api->stop || !api->get_state || !api->set_paused ||
        !api->get_frame_info || !api->get_local_player || !api->get_entity_state ||
        !api->set_entity_transform || !api->set_entity_velocity ||
        !api->set_entity_health || !api->set_entity_visible ||
        !api->set_entity_uses_collision || !api->request_model ||
        !api->is_model_loaded || !api->acquire_model_reference ||
        !api->release_model_reference || !api->set_local_player_model)
        return 3;
    if (MtaSaModernGame_GetApi(99u, sizeof(MtaSaModernGameModuleApi)) != nullptr)
        return 4;
    if (MtaSaModernGame_GetApi(MTA_SAMODERN_GAME_MODULE_ABI_VERSION, 1u) != nullptr)
        return 5;
    if (!MtaSaModernGame_GetApi(
            MTA_SAMODERN_GAME_MODULE_ABI_VERSION,
            static_cast<uint32_t>(offsetof(MtaSaModernGameModuleApi, get_local_player))))
        return 17;
    if (api->get_state() != 0u) // DETACHED
        return 17;
    if (api->stop() != MTA_SAMODERN_OK)
        return 17;
    if (api->set_paused(0) != MTA_SAMODERN_NOT_READY)
        return 17;
    if (api->set_paused(2) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 17;
    if (api->get_frame_info(nullptr) != MTA_SAMODERN_NOT_READY)
        return 17;

    MtaSaModernEntityHandle localPlayer = MTA_SAMODERN_INVALID_ENTITY;
    if (api->get_local_player(&localPlayer) != MTA_SAMODERN_NOT_READY)
        return 17;

    uint32_t error = 0;
    // The test executable has no MTA_SaModern_GetApi host export.
    if (api->start(&error) != MTA_SAMODERN_FAILED)
        return 17;
    if (error != MTA_SAMODERN_API_ERROR_EXPORT_NOT_FOUND)
        return 17;
    if (api->get_state() != 7u) // FAILED
        return 17;
    if (api->stop() != MTA_SAMODERN_OK)
        return 17;
    if (api->get_state() != 6u) // STOPPED
        return 17;

    return 0;
}
