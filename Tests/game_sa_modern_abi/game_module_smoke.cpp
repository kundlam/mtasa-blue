#include "MtaSaModernApi.h"
#include "MtaSaModernApiClient.h"
#include "MtaSaModernGameModuleApi.h"
#include "MtaSaModernGameModuleClient.h"

#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#endif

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
        !api->release_model_reference || !api->set_local_player_model ||
        !api->get_runtime_state || !api->get_local_pad_state ||
        !api->set_local_pad_state || !api->set_local_pad_previous_state ||
        !api->set_local_pad_horn_state ||
        !api->set_callbacks || !api->get_controller_key || !api->get_game_state)
        return 3;
    if (MtaSaModernGame_GetApi(99u, sizeof(MtaSaModernGameModuleApi)) != nullptr)
        return 4;
    if (MtaSaModernGame_GetApi(MTA_SAMODERN_GAME_MODULE_ABI_VERSION, 1u) != nullptr)
        return 5;
    if (!MtaSaModernGame_GetApi(
            MTA_SAMODERN_GAME_MODULE_ABI_VERSION,
            static_cast<uint32_t>(offsetof(MtaSaModernGameModuleApi, get_local_player))))
        return 6;
    if (api->get_state() != 0u) // DETACHED
        return 7;
    if (api->stop() != MTA_SAMODERN_OK)
        return 8;
    if (api->set_paused(0) != MTA_SAMODERN_NOT_READY)
        return 9;
    if (api->set_paused(2) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 10;
    if (api->get_frame_info(nullptr) != MTA_SAMODERN_NOT_READY)
        return 11;
    if (api->get_runtime_state(nullptr) != MTA_SAMODERN_NOT_READY)
        return 22;
    MtaSaModernCallbacks callbacks{};
    callbacks.struct_size = sizeof(callbacks);
    if (api->set_callbacks(&callbacks, nullptr) != MTA_SAMODERN_NOT_READY)
        return 25;
    MtaSaModernControllerState padState{};
    if (api->get_local_pad_state(&padState) != MTA_SAMODERN_NOT_READY ||
        api->set_local_pad_state(&padState) != MTA_SAMODERN_NOT_READY ||
        api->set_local_pad_previous_state(&padState) != MTA_SAMODERN_NOT_READY ||
        api->set_local_pad_horn_state(1) != MTA_SAMODERN_NOT_READY ||
        api->get_controller_key(0, 0, nullptr) != MTA_SAMODERN_NOT_READY ||
        api->get_game_state(nullptr) != MTA_SAMODERN_NOT_READY)
        return 24;

    MtaSaModernEntityHandle localPlayer = MTA_SAMODERN_INVALID_ENTITY;
    if (api->get_local_player(&localPlayer) != MTA_SAMODERN_NOT_READY)
        return 12;

    uint32_t error = 0;
    // The test executable has no MTA_SaModern_GetApi host export.
    if (api->start(&error) != MTA_SAMODERN_FAILED)
        return 13;
    if (error != MTA_SAMODERN_API_ERROR_EXPORT_NOT_FOUND)
        return 14;
    if (api->get_state() != 7u) // FAILED
        return 15;
    if (api->stop() != MTA_SAMODERN_OK)
        return 16;
    if (api->get_state() != 6u) // STOPPED
        return 17;

#if defined(_WIN32)
    HMODULE module = GetModuleHandleA("mta_sa_modern_game_module.dll");
    if (!module)
        return 18;

    MtaSaModernGameModuleClient client;
    MtaSaModernGameModuleApiError clientError = MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE;
    constexpr uint64_t requiredCapabilities =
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
    if (!client.BindFromModule(module, requiredCapabilities, &clientError))
        return 19;
    if (!client.IsBound() || client.GetState() != 6u) // STOPPED
        return 20;
    if (client.SetPaused(false) != MTA_SAMODERN_NOT_READY)
        return 21;
    uint32_t runtimeState = 0;
    if (client.GetRuntimeState(&runtimeState) != MTA_SAMODERN_NOT_READY)
        return 23;
    int32_t key = 0;
    if (client.GetControllerKey(0, 0, &key) != MTA_SAMODERN_NOT_READY)
        return 26;
    uint32_t gameStateFlags = 0;
    if (client.GetGameState(&gameStateFlags) != MTA_SAMODERN_NOT_READY)
        return 27;
    client.Reset();
#endif

    return 0;
}
