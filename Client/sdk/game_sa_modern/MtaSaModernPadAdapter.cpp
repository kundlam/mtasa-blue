#include "MtaSaModernPadAdapter.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif
#include <string.h>
#include "../game/CPad.h"

#include <cstring>
#include <type_traits>

static_assert(sizeof(CControllerState) == sizeof(MtaSaModernControllerState),
              "MTA and sa_modern controller state layouts must stay size-compatible");
static_assert(std::is_trivially_copyable<CControllerState>::value,
              "CControllerState must remain safely copyable across the adapter");

MtaSaModernPadAdapter::MtaSaModernPadAdapter(
    MtaSaModernGameModuleClient* client) noexcept
    : m_client(client)
{
}

void MtaSaModernPadAdapter::Attach(
    MtaSaModernGameModuleClient* client) noexcept
{
    m_client = client;
}

void MtaSaModernPadAdapter::Detach() noexcept
{
    m_client = nullptr;
}

bool MtaSaModernPadAdapter::IsAvailable() const noexcept
{
    return m_client &&
        m_client->IsBound() &&
        m_client->HasCapability(MTA_SAMODERN_CAP_LOCAL_PAD_INPUT);
}

MtaSaModernResult MtaSaModernPadAdapter::ReadCurrent(
    CControllerState* stateOut) const
{
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (!m_client)
        return MTA_SAMODERN_NOT_READY;

    MtaSaModernControllerState state{};
    const MtaSaModernResult result = m_client->GetLocalPadState(&state);
    if (result == MTA_SAMODERN_OK)
        std::memcpy(stateOut, &state, sizeof(state));
    return result;
}

MtaSaModernResult MtaSaModernPadAdapter::WritePrevious(
    const CControllerState* state) const
{
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (!m_client)
        return MTA_SAMODERN_NOT_READY;

    MtaSaModernControllerState snapshot{};
    std::memcpy(&snapshot, state, sizeof(snapshot));
    return m_client->SetLocalPadPreviousState(&snapshot);
}

MtaSaModernResult MtaSaModernPadAdapter::SnapshotCurrentAsPrevious() const
{
    CControllerState current{};
    const MtaSaModernResult result = ReadCurrent(&current);
    if (result != MTA_SAMODERN_OK)
        return result;
    return WritePrevious(&current);
}

MtaSaModernResult MtaSaModernPadAdapter::SetHornHistoryValue(bool active) const
{
    if (!m_client)
        return MTA_SAMODERN_NOT_READY;
    return m_client->SetLocalPadHornState(active);
}

MtaSaModernResult MtaSaModernPadAdapter::WriteCurrent(
    const CControllerState* state) const
{
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    if (!m_client)
        return MTA_SAMODERN_NOT_READY;

    MtaSaModernControllerState snapshot{};
    std::memcpy(&snapshot, state, sizeof(snapshot));
    return m_client->SetLocalPadState(&snapshot);
}
