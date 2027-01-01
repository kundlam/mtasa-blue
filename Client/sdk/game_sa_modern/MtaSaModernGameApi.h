/*
 * High-level MTA-side wrapper for the sa_modern host ABI.
 *
 * The wrapper owns no engine objects and never exposes a raw sa_modern pointer.
 */
#pragma once

#include "MtaSaModernApiClient.h"

class MtaSaModernGameApi
{
public:
    bool AttachFromCurrentProcess(
        uint64_t requiredCapabilities,
        MtaSaModernApiError* errorOut = nullptr);

    bool BindApi(
        const MtaSaModernApi* api,
        uint64_t requiredCapabilities,
        MtaSaModernApiError* errorOut = nullptr);

    void Reset();

    bool IsAttached() const;
    bool HasCapability(uint64_t capability) const;

    MtaSaModernResult GetRuntimeState(uint32_t* stateOut) const;
    MtaSaModernResult RegisterCallbacks(
        const MtaSaModernCallbacks* callbacks,
        void* user) const;
    MtaSaModernResult GetFrameInfo(MtaSaModernFrameInfo* frameOut) const;
    MtaSaModernResult SetWorldPaused(bool paused) const;
    MtaSaModernResult GetLocalPadState(MtaSaModernControllerState* stateOut) const;
    MtaSaModernResult SetLocalPadState(const MtaSaModernControllerState* state) const;
    MtaSaModernResult SetLocalPadPreviousState(const MtaSaModernControllerState* state) const;
    MtaSaModernResult SetLocalPadHornState(bool active) const;
    MtaSaModernResult GetControllerKey(uint32_t action, uint32_t controllerType, int32_t* keyOut) const;
    MtaSaModernResult GetGameState(uint32_t* flagsOut) const;

    MtaSaModernResult GetLocalPlayerHandle(
        MtaSaModernEntityHandle* entityOut) const;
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

    /* Reads the current local player into a caller-owned structure. */
    MtaSaModernResult GetLocalPlayerState(
        MtaSaModernEntityState* stateOut) const;
    MtaSaModernResult RequestModel(
        uint32_t modelId,
        uint32_t flags = 0) const;
    MtaSaModernResult IsModelLoaded(
        uint32_t modelId,
        int32_t* loadedOut) const;
    MtaSaModernResult AcquireModelReference(
        uint32_t modelId,
        uint32_t flags,
        MtaSaModernModelReferenceHandle* referenceOut) const;
    MtaSaModernResult ReleaseModelReference(
        MtaSaModernModelReferenceHandle reference) const;
    MtaSaModernResult SetLocalPlayerModel(
        MtaSaModernEntityHandle player,
        uint32_t modelId,
        MtaSaModernModelReferenceHandle modelReference) const;

private:
    const MtaSaModernApi* m_api = nullptr;
    uint64_t m_capabilities = 0;
};
