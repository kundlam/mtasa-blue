#pragma once

#include "MtaSaModernGameModuleApi.h"

enum MtaSaModernGameModuleApiError
{
    MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE = 0,
    MTA_SAMODERN_GAME_MODULE_API_ERROR_NULL_TABLE,
    MTA_SAMODERN_GAME_MODULE_API_ERROR_STRUCT_TOO_SMALL,
    MTA_SAMODERN_GAME_MODULE_API_ERROR_ABI_MISMATCH,
    MTA_SAMODERN_GAME_MODULE_API_ERROR_CAPABILITY_MISSING,
    MTA_SAMODERN_GAME_MODULE_API_ERROR_ENTRY_POINT_MISSING
};

/*
 * Validated MTA-side view of the game-module ABI. The module owns the table;
 * this wrapper never owns or unloads the DLL.
 */
class MtaSaModernGameModuleClient
{
public:
    bool BindApi(
        const MtaSaModernGameModuleApi* api,
        uint64_t requiredCapabilities,
        MtaSaModernGameModuleApiError* errorOut = nullptr);

    /* Resolve MtaSaModernGame_GetApi from an already loaded module handle. */
    bool BindFromModule(
        void* moduleHandle,
        uint64_t requiredCapabilities,
        MtaSaModernGameModuleApiError* errorOut = nullptr);

    void Reset();
    bool IsBound() const;
    bool HasCapability(uint64_t capability) const;
    const MtaSaModernGameModuleApi* GetApi() const;

    MtaSaModernResult Start(uint32_t* errorOut = nullptr) const;
    MtaSaModernResult Stop() const;
    uint32_t GetState() const;
    MtaSaModernResult GetRuntimeState(uint32_t* stateOut) const;
    MtaSaModernResult GetControllerKey(uint32_t action, uint32_t controllerType, int32_t* keyOut) const;
    MtaSaModernResult GetGameState(uint32_t* flagsOut) const;
    MtaSaModernResult GetLocalPadState(MtaSaModernControllerState* stateOut) const;
    MtaSaModernResult SetLocalPadState(const MtaSaModernControllerState* state) const;
    MtaSaModernResult SetLocalPadPreviousState(const MtaSaModernControllerState* state) const;
    MtaSaModernResult SetLocalPadHornState(bool active) const;
    MtaSaModernResult SetCallbacks(
        const MtaSaModernCallbacks* callbacks,
        void* user) const;
    MtaSaModernResult SetPaused(bool paused) const;
    MtaSaModernResult GetFrameInfo(MtaSaModernFrameInfo* frameOut) const;
    MtaSaModernResult GetLocalPlayer(MtaSaModernEntityHandle* entityOut) const;
    MtaSaModernResult GetEntityState(
        MtaSaModernEntityHandle entity,
        MtaSaModernEntityState* stateOut) const;
    MtaSaModernResult SetEntityTransform(
        MtaSaModernEntityHandle entity,
        const MtaSaModernTransform* transform) const;
    MtaSaModernResult SetEntityVelocity(
        MtaSaModernEntityHandle entity,
        const MtaSaModernVec3* velocity) const;
    MtaSaModernResult SetEntityHealth(
        MtaSaModernEntityHandle entity,
        float health,
        float armour) const;
    MtaSaModernResult SetEntityVisible(
        MtaSaModernEntityHandle entity,
        bool visible) const;
    MtaSaModernResult SetEntityUsesCollision(
        MtaSaModernEntityHandle entity,
        bool enabled) const;
    MtaSaModernResult SetLocalPlayerModel(
        MtaSaModernEntityHandle player,
        uint32_t modelId,
        MtaSaModernModelReferenceHandle modelReference) const;
    MtaSaModernResult RequestModel(uint32_t modelId, uint32_t flags = 0) const;
    MtaSaModernResult IsModelLoaded(uint32_t modelId, int32_t* loadedOut) const;
    MtaSaModernResult AcquireModelReference(
        uint32_t modelId,
        uint32_t flags,
        MtaSaModernModelReferenceHandle* referenceOut) const;
    MtaSaModernResult ReleaseModelReference(
        MtaSaModernModelReferenceHandle reference) const;

private:
    const MtaSaModernGameModuleApi* m_api = nullptr;
    uint64_t m_capabilities = 0;
};
