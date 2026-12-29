#include "MtaSaModernInputBridge.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif
#include "../game/CPad.h"

MtaSaModernInputBridge::MtaSaModernInputBridge(
    MtaSaModernGameModuleClient* client) noexcept
    : m_client(client),
      m_pad(client)
{
}

MtaSaModernResult MtaSaModernInputBridge::Attach(
    MtaSaModernGameModuleClient* client) noexcept
{
    if (m_registered)
        return MTA_SAMODERN_IN_USE;

    m_client = client;
    m_pad.Attach(client);
    m_lastResult = MTA_SAMODERN_NOT_READY;
    return MTA_SAMODERN_OK;
}

MtaSaModernResult MtaSaModernInputBridge::Register(
    MtaSaModernPadUpdateHandler handler,
    void* user)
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

    m_handler = handler;
    m_user = user;
    const MtaSaModernResult result = m_client->SetCallbacks(&callbacks, this);
    if (result != MTA_SAMODERN_OK)
    {
        m_handler = nullptr;
        m_user = nullptr;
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

void MtaSaModernInputBridge::ProcessPadUpdate(
    const MtaSaModernFrameInfo* frame)
{
    if (!m_registered || !m_handler)
        return;

    CControllerState state{};
    m_lastResult = m_pad.ReadCurrent(&state);
    if (m_lastResult != MTA_SAMODERN_OK)
        return;

    // Preserve the host's freshly sampled controller state as the previous
    // state before MTA control binds modify the current state.
    m_lastResult = m_pad.WritePrevious(&state);
    if (m_lastResult != MTA_SAMODERN_OK)
        return;

    m_handler(m_user, &state, frame);

    m_lastResult = m_pad.WriteCurrent(&state);
    if (m_lastResult != MTA_SAMODERN_OK)
        return;

    m_lastResult = m_pad.SetHornHistoryValue(state.ShockButtonL == 255);
}
