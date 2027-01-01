#include "MtaSaModernGameSession.h"

#include <cstddef>
#include <cstdlib>

namespace
{
    constexpr size_t OBSERVER_CALLBACKS_V1_MIN_SIZE =
        offsetof(MtaSaModernCallbacks, on_engine_ready);

    void SetError(MtaSaModernApiError* errorOut, MtaSaModernApiError error)
    {
        if (errorOut)
            *errorOut = error;
    }
}

MtaSaModernGameSession::~MtaSaModernGameSession()
{
    if (m_api.IsAttached())
    {
        // Host callbacks carry this as their user pointer. Destruction from a
        // non-game thread cannot safely unregister them, so fail fast instead
        // of leaving a dangling callback target in the running engine.
        if (Stop() != MTA_SAMODERN_OK)
            std::abort();
    }
}

bool MtaSaModernGameSession::StartFromCurrentProcess(
    uint64_t requiredCapabilities,
    const MtaSaModernCallbacks* observerCallbacks,
    void* observerUser,
    MtaSaModernApiError* errorOut)
{
    if (m_api.IsAttached())
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
        return false;
    }

    m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::ATTACHING),
        std::memory_order_release);

    if (!m_api.AttachFromCurrentProcess(requiredCapabilities, errorOut))
    {
        m_state.store(
            static_cast<uint32_t>(MtaSaModernGameSessionState::FAILED),
            std::memory_order_release);
        return false;
    }

    return StartBoundApi(observerCallbacks, observerUser, errorOut);
}

bool MtaSaModernGameSession::StartWithApi(
    const MtaSaModernApi* api,
    uint64_t requiredCapabilities,
    const MtaSaModernCallbacks* observerCallbacks,
    void* observerUser,
    MtaSaModernApiError* errorOut)
{
    if (m_api.IsAttached())
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
        return false;
    }

    m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::ATTACHING),
        std::memory_order_release);

    if (!m_api.BindApi(api, requiredCapabilities, errorOut))
    {
        m_state.store(
            static_cast<uint32_t>(MtaSaModernGameSessionState::FAILED),
            std::memory_order_release);
        return false;
    }

    return StartBoundApi(observerCallbacks, observerUser, errorOut);
}

bool MtaSaModernGameSession::StartBoundApi(
    const MtaSaModernCallbacks* observerCallbacks,
    void* observerUser,
    MtaSaModernApiError* errorOut)
{
    if (!CopyObserverCallbacks(observerCallbacks, errorOut))
    {
        ResetAfterFailure();
        return false;
    }

    m_observerUser = observerUser;
    m_readyCallbackDelivered = false;
    m_hostCallbacks = {};
    m_hostCallbacks.struct_size =
        static_cast<uint32_t>(sizeof(m_hostCallbacks));
    m_hostCallbacks.on_engine_ready = &OnHostEngineReady;
    m_hostCallbacks.on_frame_begin = &OnHostFrameBegin;
    m_hostCallbacks.on_pad_updated = &OnHostPadUpdated;
    m_hostCallbacks.on_engine_shutdown = &OnHostEngineShutdown;

    m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::ATTACHED),
        std::memory_order_release);

    const MtaSaModernResult callbackResult =
        m_api.RegisterCallbacks(&m_hostCallbacks, this);
    if (callbackResult != MTA_SAMODERN_OK)
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
        ResetAfterFailure();
        return false;
    }

    // A READY callback may run synchronously inside set_callbacks. An observer
    // is allowed to stop the session from that callback, so do not resurrect a
    // session that has already detached before registration returns.
    if (!m_api.IsAttached())
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
        return false;
    }

    uint32_t runtimeState = MTA_SAMODERN_STATE_STARTING;
    const MtaSaModernResult stateResult = m_api.GetRuntimeState(&runtimeState);
    if (stateResult != MTA_SAMODERN_OK)
    {
        // The host may have completed shutdown and invoked our callback while
        // the state query was being made. In that case the callback already
        // detached this session and its state must be preserved.
        if (!m_api.IsAttached())
        {
            SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
            return false;
        }

        // Registration succeeded, so unregister before dropping the user
        // pointer. Otherwise the host would retain a callback to this object.
        m_api.RegisterCallbacks(nullptr, nullptr);
        SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
        ResetAfterFailure();
        return false;
    }

    if (runtimeState == MTA_SAMODERN_STATE_READY ||
        runtimeState == MTA_SAMODERN_STATE_RUNNING)
    {
        // The host sends on_engine_ready once per engine lifetime. If this
        // session attaches after that notification was already sent to a
        // previous consumer, deliver readiness once for this new session.
        if (!m_readyCallbackDelivered)
            OnHostEngineReady(this);

        // A late-attach observer may detach synchronously from its READY
        // callback. Preserve that terminal state instead of returning success
        // for a session that no longer owns a host registration.
        if (!m_api.IsAttached())
        {
            SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
            return false;
        }

        if (runtimeState == MTA_SAMODERN_STATE_RUNNING)
        {
            m_state.store(
                static_cast<uint32_t>(MtaSaModernGameSessionState::RUNNING),
                std::memory_order_release);
        }
    }
    else if (runtimeState == MTA_SAMODERN_STATE_STOPPING ||
             runtimeState == MTA_SAMODERN_STATE_STOPPED ||
             runtimeState == MTA_SAMODERN_STATE_FAILED)
    {
        // The host may have begun shutdown between registration and state
        // query. Remove our callback if the host still accepts registration;
        // the shutdown callback itself may already have reset this session.
        if (m_api.IsAttached())
            m_api.RegisterCallbacks(nullptr, nullptr);
        SetError(errorOut, MTA_SAMODERN_API_ERROR_HOST_REJECTED);
        ResetAfterFailure();
        return false;
    }

    SetError(errorOut, MTA_SAMODERN_API_ERROR_NONE);
    return true;
}

bool MtaSaModernGameSession::CopyObserverCallbacks(
    const MtaSaModernCallbacks* callbacks,
    MtaSaModernApiError* errorOut)
{
    m_observerCallbacks = {};
    m_observerCallbacks.struct_size =
        static_cast<uint32_t>(sizeof(m_observerCallbacks));

    if (!callbacks)
        return true;

    if (callbacks->struct_size < OBSERVER_CALLBACKS_V1_MIN_SIZE)
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_STRUCT_TOO_SMALL);
        return false;
    }

#define MTA_SAMODERN_COPY_OBSERVER(field)                                      \
    if (callbacks->struct_size >=                                            \
        offsetof(MtaSaModernCallbacks, field) + sizeof(callbacks->field))    \
        m_observerCallbacks.field = callbacks->field

    MTA_SAMODERN_COPY_OBSERVER(on_engine_ready);
    MTA_SAMODERN_COPY_OBSERVER(on_frame_begin);
    MTA_SAMODERN_COPY_OBSERVER(on_pad_updated);
    MTA_SAMODERN_COPY_OBSERVER(on_engine_shutdown);

#undef MTA_SAMODERN_COPY_OBSERVER

    if (callbacks->struct_size >=
            offsetof(MtaSaModernCallbacks, on_before_render) +
                sizeof(callbacks->on_before_render) &&
        callbacks->on_before_render)
    {
        SetError(errorOut, MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING);
        return false;
    }

    return true;
}

MtaSaModernResult MtaSaModernGameSession::Stop()
{
    if (!m_api.IsAttached())
    {
        m_state.store(
            static_cast<uint32_t>(MtaSaModernGameSessionState::STOPPED),
            std::memory_order_release);
        return MTA_SAMODERN_OK;
    }

    m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::STOPPING),
        std::memory_order_release);

    const MtaSaModernResult result =
        m_api.RegisterCallbacks(nullptr, nullptr);
    if (result != MTA_SAMODERN_OK)
    {
        uint32_t runtimeState = MTA_SAMODERN_STATE_STARTING;
        MtaSaModernGameSessionState restoredState =
            MtaSaModernGameSessionState::ATTACHED;
        if (m_api.GetRuntimeState(&runtimeState) == MTA_SAMODERN_OK)
        {
            switch (runtimeState)
            {
                case MTA_SAMODERN_STATE_READY:
                    restoredState = MtaSaModernGameSessionState::READY;
                    break;
                case MTA_SAMODERN_STATE_RUNNING:
                    restoredState = MtaSaModernGameSessionState::RUNNING;
                    break;
                case MTA_SAMODERN_STATE_STOPPING:
                    restoredState = MtaSaModernGameSessionState::STOPPING;
                    break;
                case MTA_SAMODERN_STATE_STOPPED:
                    // The host has completed teardown and cannot invoke our
                    // callback again. It has already flushed outstanding
                    // leases, so dropping the table is now safe.
                    m_api.Reset();
                    m_observerCallbacks = {};
                    m_observerUser = nullptr;
                    m_readyCallbackDelivered = false;
                    m_hostCallbacks = {};
                    restoredState = MtaSaModernGameSessionState::STOPPED;
                    break;
                case MTA_SAMODERN_STATE_FAILED:
                    restoredState = MtaSaModernGameSessionState::FAILED;
                    break;
                default:
                    restoredState = MtaSaModernGameSessionState::ATTACHED;
                    break;
            }
        }
        m_state.store(static_cast<uint32_t>(restoredState),
                      std::memory_order_release);
        return restoredState == MtaSaModernGameSessionState::STOPPED
            ? MTA_SAMODERN_OK
            : result;
    }

    m_api.Reset();
    m_observerCallbacks = {};
    m_observerUser = nullptr;
    m_readyCallbackDelivered = false;
    m_hostCallbacks = {};
    m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::STOPPED),
        std::memory_order_release);
    return MTA_SAMODERN_OK;
}

MtaSaModernResult MtaSaModernGameSession::SetObserverCallbacks(
    const MtaSaModernCallbacks* callbacks,
    void* observerUser)
{
    if (!m_api.IsAttached())
        return MTA_SAMODERN_NOT_READY;

    const MtaSaModernCallbacks previousCallbacks = m_observerCallbacks;
    void* const previousUser = m_observerUser;

    MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
    if (!CopyObserverCallbacks(callbacks, &error))
    {
        m_observerCallbacks = previousCallbacks;
        m_observerUser = previousUser;
        return error == MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING
            ? MTA_SAMODERN_UNSUPPORTED
            : MTA_SAMODERN_INVALID_ARGUMENT;
    }

    m_observerUser = callbacks ? observerUser : nullptr;

    // Re-register the existing host trampoline. Besides keeping the host's
    // callback table synchronized, this enforces its main-thread contract.
    const MtaSaModernResult result =
        m_api.RegisterCallbacks(&m_hostCallbacks, this);
    if (result != MTA_SAMODERN_OK)
    {
        m_observerCallbacks = previousCallbacks;
        m_observerUser = previousUser;
    }
    return result;
}

MtaSaModernGameSessionState MtaSaModernGameSession::GetState() const noexcept
{
    return static_cast<MtaSaModernGameSessionState>(
        m_state.load(std::memory_order_acquire));
}

bool MtaSaModernGameSession::IsAttached() const noexcept
{
    return m_api.IsAttached();
}

MtaSaModernGameApi& MtaSaModernGameSession::GetApi() noexcept
{
    return m_api;
}

const MtaSaModernGameApi& MtaSaModernGameSession::GetApi() const noexcept
{
    return m_api;
}

void MtaSaModernGameSession::ResetAfterFailure()
{
    m_api.Reset();
    m_observerCallbacks = {};
    m_observerUser = nullptr;
    m_readyCallbackDelivered = false;
    m_hostCallbacks = {};
    m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::FAILED),
        std::memory_order_release);
}

void MTA_SAMODERN_CALL MtaSaModernGameSession::OnHostEngineReady(void* user)
{
    auto* session = static_cast<MtaSaModernGameSession*>(user);
    if (!session)
        return;

    session->m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::READY),
        std::memory_order_release);

    if (!session->m_readyCallbackDelivered)
    {
        session->m_readyCallbackDelivered = true;
        if (session->m_observerCallbacks.on_engine_ready)
            session->m_observerCallbacks.on_engine_ready(session->m_observerUser);
    }
}

void MTA_SAMODERN_CALL MtaSaModernGameSession::OnHostFrameBegin(
    void* user,
    const MtaSaModernFrameInfo* frame)
{
    auto* session = static_cast<MtaSaModernGameSession*>(user);
    if (!session)
        return;

    session->m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::RUNNING),
        std::memory_order_release);

    if (session->m_observerCallbacks.on_frame_begin)
        session->m_observerCallbacks.on_frame_begin(
            session->m_observerUser, frame);
}

void MTA_SAMODERN_CALL MtaSaModernGameSession::OnHostPadUpdated(
    void* user,
    const MtaSaModernFrameInfo* frame)
{
    auto* session = static_cast<MtaSaModernGameSession*>(user);
    if (!session || !session->m_observerCallbacks.on_pad_updated)
        return;

    session->m_observerCallbacks.on_pad_updated(
        session->m_observerUser, frame);
}

void MTA_SAMODERN_CALL MtaSaModernGameSession::OnHostEngineShutdown(void* user)
{
    auto* session = static_cast<MtaSaModernGameSession*>(user);
    if (!session)
        return;

    session->m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::STOPPING),
        std::memory_order_release);

    // The observer runs before the host flushes model-reference leases. It can
    // release all active leases through session.GetApi() at this point.
    if (session->m_observerCallbacks.on_engine_shutdown)
        session->m_observerCallbacks.on_engine_shutdown(
            session->m_observerUser);

    session->m_api.Reset();
    session->m_observerCallbacks = {};
    session->m_observerUser = nullptr;
    session->m_readyCallbackDelivered = false;
    session->m_hostCallbacks = {};
    session->m_state.store(
        static_cast<uint32_t>(MtaSaModernGameSessionState::STOPPED),
        std::memory_order_release);
}
