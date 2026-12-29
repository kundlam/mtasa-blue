/*
 * Process-level session bootstrap for the sa_modern host ABI.
 *
 * This class attaches the typed MTA consumer to the current process host,
 * registers lifecycle/frame callbacks, and detaches them on the game thread.
 * It is the bridge owner for a future game_sa_modern CGame implementation;
 * it does not implement CGame or embed MTA Core by itself.
 */
#pragma once

#include "MtaSaModernGameApi.h"

#include <atomic>
#include <cstdint>

enum class MtaSaModernGameSessionState : uint32_t
{
    DETACHED = 0,
    ATTACHING = 1,
    ATTACHED = 2,
    READY = 3,
    RUNNING = 4,
    STOPPING = 5,
    STOPPED = 6,
    FAILED = 7
};

class MtaSaModernGameSession
{
public:
    // Stop the session explicitly on the game thread before destroying the
    // owning game module. The destructor fail-fast checks this requirement
    // because host callbacks retain this object's address as their user data.
    ~MtaSaModernGameSession();

    MtaSaModernGameSession() = default;
    MtaSaModernGameSession(const MtaSaModernGameSession&) = delete;
    MtaSaModernGameSession& operator=(const MtaSaModernGameSession&) = delete;

    bool StartFromCurrentProcess(
        uint64_t requiredCapabilities,
        const MtaSaModernCallbacks* observerCallbacks = nullptr,
        void* observerUser = nullptr,
        MtaSaModernApiError* errorOut = nullptr);

    bool StartWithApi(
        const MtaSaModernApi* api,
        uint64_t requiredCapabilities,
        const MtaSaModernCallbacks* observerCallbacks = nullptr,
        void* observerUser = nullptr,
        MtaSaModernApiError* errorOut = nullptr);

    MtaSaModernResult Stop();
    MtaSaModernResult SetObserverCallbacks(
        const MtaSaModernCallbacks* callbacks,
        void* observerUser);

    MtaSaModernGameSessionState GetState() const noexcept;
    bool IsAttached() const noexcept;

    MtaSaModernGameApi& GetApi() noexcept;
    const MtaSaModernGameApi& GetApi() const noexcept;

private:
    bool StartBoundApi(
        const MtaSaModernCallbacks* observerCallbacks,
        void* observerUser,
        MtaSaModernApiError* errorOut);

    bool CopyObserverCallbacks(
        const MtaSaModernCallbacks* callbacks,
        MtaSaModernApiError* errorOut);

    void ResetAfterFailure();

    static void MTA_SAMODERN_CALL OnHostEngineReady(void* user);
    static void MTA_SAMODERN_CALL OnHostFrameBegin(
        void* user,
        const MtaSaModernFrameInfo* frame);
    static void MTA_SAMODERN_CALL OnHostEngineShutdown(void* user);
    static void MTA_SAMODERN_CALL OnHostPadUpdated(
        void* user,
        const MtaSaModernFrameInfo* frame);

    std::atomic<uint32_t> m_state{
        static_cast<uint32_t>(MtaSaModernGameSessionState::DETACHED)};
    MtaSaModernGameApi m_api;
    MtaSaModernCallbacks m_observerCallbacks{};
    void* m_observerUser = nullptr;
    bool m_readyCallbackDelivered = false;
    MtaSaModernCallbacks m_hostCallbacks{};
};
