#include "MtaSaModernInputBridge.h"

MtaSaModernInputBridge::MtaSaModernInputBridge(
    MtaSaModernGameModuleClient* client) noexcept
    : m_client(client)
{
}

MtaSaModernResult MtaSaModernInputBridge::Attach(
    MtaSaModernGameModuleClient* client) noexcept
{
    if (m_registered)
        return MTA_SAMODERN_IN_USE;

    m_client = client;
    m_lastResult = MTA_SAMODERN_NOT_READY;
    return MTA_SAMODERN_OK;
}

MtaSaModernResult MtaSaModernInputBridge::Register(
    MtaSaModernPadUpdateHandler handler,
    void* user,
    MtaSaModernFrameHandler frameBeginHandler,
    void* frameBeginUser,
    MtaSaModernFrameHandler padUpdatedHandler,
    void* padUpdatedUser)
{
    if (m_registered)
        return MTA_SAMODERN_IN_USE;
    if (!m_client || !m_client->IsBound())
        return MTA_SAMODERN_NOT_READY;
    if (!handler)
        return MTA_SAMODERN_INVALID_ARGUMENT;

    constexpr uint64_t required =
        MTA_SAMODERN_CAP_LIFECYCLE |
        MTA_SAMODERN_CAP_FRAME_CALLBACKS |
        MTA_SAMODERN_CAP_LOCAL_PAD_INPUT |
        MTA_SAMODERN_CAP_PAD_UPDATE_CALLBACK;
    if (!m_client->HasCapability(required))
        return MTA_SAMODERN_UNSUPPORTED;

    MtaSaModernCallbacks callbacks{};
    callbacks.struct_size = sizeof(callbacks);
    callbacks.on_pad_updated = &OnPadUpdated;
    callbacks.on_frame_begin = frameBeginHandler ? &OnFrameBegin : nullptr;

    m_handler = handler;
    m_user = user;
    m_frameBeginHandler = frameBeginHandler;
    m_frameBeginUser = frameBeginUser;
    m_padUpdatedHandler = padUpdatedHandler;
    m_padUpdatedUser = padUpdatedUser;
    const MtaSaModernResult result = m_client->SetCallbacks(&callbacks, this);
    if (result != MTA_SAMODERN_OK)
    {
        m_handler = nullptr;
        m_user = nullptr;
        m_frameBeginHandler = nullptr;
        m_frameBeginUser = nullptr;
        m_padUpdatedHandler = nullptr;
        m_padUpdatedUser = nullptr;
        return result;
    }

    m_registered = true;
    m_lastResult = MTA_SAMODERN_OK;
    return MTA_SAMODERN_OK;
}

MtaSaModernResult MtaSaModernInputBridge::Unregister()
{
    if (!m_registered)
        return MTA_SAMODERN_OK;
    if (!m_client || !m_client->IsBound())
        return MTA_SAMODERN_NOT_READY;

    MtaSaModernCallbacks callbacks{};
    callbacks.struct_size = sizeof(callbacks);
    const MtaSaModernResult result = m_client->SetCallbacks(&callbacks, nullptr);
    if (result != MTA_SAMODERN_OK)
        return result;

    m_registered = false;
    m_handler = nullptr;
    m_user = nullptr;
    m_frameBeginHandler = nullptr;
    m_frameBeginUser = nullptr;
    m_padUpdatedHandler = nullptr;
    m_padUpdatedUser = nullptr;
    m_lastResult = MTA_SAMODERN_NOT_READY;
    return MTA_SAMODERN_OK;
}

void MTA_SAMODERN_GAME_MODULE_CALL MtaSaModernInputBridge::OnPadUpdated(
    void* user,
    const MtaSaModernFrameInfo* frame)
{
    auto* bridge = static_cast<MtaSaModernInputBridge*>(user);
    if (bridge)
        bridge->ProcessPadUpdate(frame);
}

void MTA_SAMODERN_GAME_MODULE_CALL MtaSaModernInputBridge::OnFrameBegin(
    void* user,
    const MtaSaModernFrameInfo* frame)
{
    auto* bridge = static_cast<MtaSaModernInputBridge*>(user);
    if (bridge)
        bridge->ProcessFrameBegin(frame);
}

void MtaSaModernInputBridge::ProcessFrameBegin(
    const MtaSaModernFrameInfo* frame)
{
    if (m_registered && m_frameBeginHandler)
        m_frameBeginHandler(m_frameBeginUser, frame);
}

void MtaSaModernInputBridge::ProcessPadUpdate(
    const MtaSaModernFrameInfo* frame)
{
    if (!m_registered || !m_handler || !m_client)
        return;

    MtaSaModernControllerState state{};
    m_lastResult = m_client->GetLocalPadState(&state);
    if (m_lastResult != MTA_SAMODERN_OK)
        return;

    // Preserve the host's freshly sampled controller state before MTA binds
    // replace it, matching the old CPad previous-state timing.
    m_lastResult = m_client->SetLocalPadPreviousState(&state);
    if (m_lastResult != MTA_SAMODERN_OK)
        return;

    m_handler(m_user, &state, frame);

    m_lastResult = m_client->SetLocalPadState(&state);
    if (m_lastResult != MTA_SAMODERN_OK)
        return;

    m_lastResult = m_client->SetLocalPadHornState(state.shock_button_l == 255);
    if (m_lastResult == MTA_SAMODERN_OK && m_padUpdatedHandler)
        m_padUpdatedHandler(m_padUpdatedUser, frame);
}
