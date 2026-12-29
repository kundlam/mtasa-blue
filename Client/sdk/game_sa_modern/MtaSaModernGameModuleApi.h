#pragma once

#include "MtaSaModernApi.h"

#if defined(_WIN32)
#define MTA_SAMODERN_GAME_MODULE_CALL __cdecl
#if defined(MTA_SAMODERN_GAME_MODULE_BUILD)
#if defined(__cplusplus)
#define MTA_SAMODERN_GAME_MODULE_EXPORT extern "C" __declspec(dllexport)
#else
#define MTA_SAMODERN_GAME_MODULE_EXPORT __declspec(dllexport)
#endif
#else
#if defined(__cplusplus)
#define MTA_SAMODERN_GAME_MODULE_EXPORT extern "C" __declspec(dllimport)
#else
#define MTA_SAMODERN_GAME_MODULE_EXPORT __declspec(dllimport)
#endif
#endif
#else
#define MTA_SAMODERN_GAME_MODULE_CALL
#if defined(__cplusplus)
#define MTA_SAMODERN_GAME_MODULE_EXPORT extern "C"
#else
#define MTA_SAMODERN_GAME_MODULE_EXPORT
#endif
#endif

#define MTA_SAMODERN_GAME_MODULE_ABI_VERSION 2u
#define MTA_SAMODERN_GAME_MODULE_GET_API_SYMBOL "MtaSaModernGame_GetApi"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Values returned by MtaSaModernGameModuleApi::get_state. These mirror the
 * process session states; STOPPED means the host has removed all callbacks
 * and flushed its model-reference leases.
 */
typedef enum MtaSaModernGameModuleState
{
    MTA_SAMODERN_GAME_MODULE_STATE_DETACHED = 0,
    MTA_SAMODERN_GAME_MODULE_STATE_ATTACHING = 1,
    MTA_SAMODERN_GAME_MODULE_STATE_ATTACHED = 2,
    MTA_SAMODERN_GAME_MODULE_STATE_READY = 3,
    MTA_SAMODERN_GAME_MODULE_STATE_RUNNING = 4,
    MTA_SAMODERN_GAME_MODULE_STATE_STOPPING = 5,
    MTA_SAMODERN_GAME_MODULE_STATE_STOPPED = 6,
    MTA_SAMODERN_GAME_MODULE_STATE_FAILED = 7
} MtaSaModernGameModuleState;

typedef struct MtaSaModernGameModuleApi
{
    uint32_t struct_size;
    uint32_t abi_version;
    uint64_t capabilities;

    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* start)(uint32_t* error_out);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* stop)(void);
    uint32_t (MTA_SAMODERN_GAME_MODULE_CALL* get_state)(void);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_paused)(int32_t paused);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* get_frame_info)(MtaSaModernFrameInfo* frame_out);

    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* get_local_player)(MtaSaModernEntityHandle* entity_out);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* get_entity_state)(MtaSaModernEntityHandle entity, MtaSaModernEntityState* state_out);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_entity_transform)(MtaSaModernEntityHandle entity, const MtaSaModernTransform* transform);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_entity_velocity)(MtaSaModernEntityHandle entity, const MtaSaModernVec3* velocity);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_entity_health)(MtaSaModernEntityHandle entity, float health, float armour);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_entity_visible)(MtaSaModernEntityHandle entity, int32_t visible);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_entity_uses_collision)(MtaSaModernEntityHandle entity, int32_t enabled);

    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* request_model)(uint32_t model_id, uint32_t flags);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* is_model_loaded)(uint32_t model_id, int32_t* loaded_out);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* acquire_model_reference)(uint32_t model_id, uint32_t flags, MtaSaModernModelReferenceHandle* reference_out);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* release_model_reference)(MtaSaModernModelReferenceHandle reference);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_local_player_model)(MtaSaModernEntityHandle player, uint32_t model_id, MtaSaModernModelReferenceHandle model_reference);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* get_runtime_state)(uint32_t* state_out);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* get_local_pad_state)(MtaSaModernControllerState* state_out);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_local_pad_state)(const MtaSaModernControllerState* state);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_local_pad_previous_state)(const MtaSaModernControllerState* state);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_local_pad_horn_state)(int32_t active);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* set_callbacks)(
        const MtaSaModernCallbacks* callbacks, void* user);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* get_controller_key)(
        uint32_t action, uint32_t controller_type, int32_t* key_out);
    int32_t (MTA_SAMODERN_GAME_MODULE_CALL* get_game_state)(uint32_t* flags_out);
} MtaSaModernGameModuleApi;

#ifdef __cplusplus
}
#endif

MTA_SAMODERN_GAME_MODULE_EXPORT const MtaSaModernGameModuleApi* MTA_SAMODERN_GAME_MODULE_CALL
MtaSaModernGame_GetApi(uint32_t requested_abi_version, uint32_t caller_struct_size);

typedef const MtaSaModernGameModuleApi*(MTA_SAMODERN_GAME_MODULE_CALL*
    MtaSaModernGameModuleGetApiFn)(uint32_t requested_abi_version, uint32_t caller_struct_size);
