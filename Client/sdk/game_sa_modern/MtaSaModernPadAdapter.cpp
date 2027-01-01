#include "MtaSaModernPadAdapter.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif
#include <string.h>
#include "../game/CPad.h"

#include <cstddef>
#include <cstring>
#include <type_traits>

static_assert(sizeof(CControllerState) == sizeof(MtaSaModernControllerState),
              "MTA and sa_modern controller state layouts must stay size-compatible");
static_assert(std::is_standard_layout<CControllerState>::value,
              "CControllerState must remain standard-layout for ABI offset checks");
static_assert(std::is_trivially_copyable<CControllerState>::value,
              "CControllerState must remain safely copyable across the adapter");
static_assert(offsetof(CControllerState, LeftStickX) == offsetof(MtaSaModernControllerState, left_stick_x),
              "Controller ABI field offset mismatch: LeftStickX");
static_assert(offsetof(CControllerState, LeftStickY) == offsetof(MtaSaModernControllerState, left_stick_y),
              "Controller ABI field offset mismatch: LeftStickY");
static_assert(offsetof(CControllerState, RightStickX) == offsetof(MtaSaModernControllerState, right_stick_x),
              "Controller ABI field offset mismatch: RightStickX");
static_assert(offsetof(CControllerState, RightStickY) == offsetof(MtaSaModernControllerState, right_stick_y),
              "Controller ABI field offset mismatch: RightStickY");
static_assert(offsetof(CControllerState, LeftShoulder1) == offsetof(MtaSaModernControllerState, left_shoulder1),
              "Controller ABI field offset mismatch: LeftShoulder1");
static_assert(offsetof(CControllerState, LeftShoulder2) == offsetof(MtaSaModernControllerState, left_shoulder2),
              "Controller ABI field offset mismatch: LeftShoulder2");
static_assert(offsetof(CControllerState, RightShoulder1) == offsetof(MtaSaModernControllerState, right_shoulder1),
              "Controller ABI field offset mismatch: RightShoulder1");
static_assert(offsetof(CControllerState, RightShoulder2) == offsetof(MtaSaModernControllerState, right_shoulder2),
              "Controller ABI field offset mismatch: RightShoulder2");
static_assert(offsetof(CControllerState, DPadUp) == offsetof(MtaSaModernControllerState, dpad_up),
              "Controller ABI field offset mismatch: DPadUp");
static_assert(offsetof(CControllerState, DPadDown) == offsetof(MtaSaModernControllerState, dpad_down),
              "Controller ABI field offset mismatch: DPadDown");
static_assert(offsetof(CControllerState, DPadLeft) == offsetof(MtaSaModernControllerState, dpad_left),
              "Controller ABI field offset mismatch: DPadLeft");
static_assert(offsetof(CControllerState, DPadRight) == offsetof(MtaSaModernControllerState, dpad_right),
              "Controller ABI field offset mismatch: DPadRight");
static_assert(offsetof(CControllerState, Start) == offsetof(MtaSaModernControllerState, start),
              "Controller ABI field offset mismatch: Start");
static_assert(offsetof(CControllerState, Select) == offsetof(MtaSaModernControllerState, select),
              "Controller ABI field offset mismatch: Select");
static_assert(offsetof(CControllerState, ButtonSquare) == offsetof(MtaSaModernControllerState, button_square),
              "Controller ABI field offset mismatch: ButtonSquare");
static_assert(offsetof(CControllerState, ButtonTriangle) == offsetof(MtaSaModernControllerState, button_triangle),
              "Controller ABI field offset mismatch: ButtonTriangle");
static_assert(offsetof(CControllerState, ButtonCross) == offsetof(MtaSaModernControllerState, button_cross),
              "Controller ABI field offset mismatch: ButtonCross");
static_assert(offsetof(CControllerState, ButtonCircle) == offsetof(MtaSaModernControllerState, button_circle),
              "Controller ABI field offset mismatch: ButtonCircle");
static_assert(offsetof(CControllerState, ShockButtonL) == offsetof(MtaSaModernControllerState, shock_button_l),
              "Controller ABI field offset mismatch: ShockButtonL");
static_assert(offsetof(CControllerState, ShockButtonR) == offsetof(MtaSaModernControllerState, shock_button_r),
              "Controller ABI field offset mismatch: ShockButtonR");
static_assert(offsetof(CControllerState, m_bChatIndicated) == offsetof(MtaSaModernControllerState, chat_indicated),
              "Controller ABI field offset mismatch: m_bChatIndicated");
static_assert(offsetof(CControllerState, m_bPedWalk) == offsetof(MtaSaModernControllerState, ped_walk),
              "Controller ABI field offset mismatch: m_bPedWalk");
static_assert(offsetof(CControllerState, m_bVehicleMouseLook) == offsetof(MtaSaModernControllerState, vehicle_mouse_look),
              "Controller ABI field offset mismatch: m_bVehicleMouseLook");
static_assert(offsetof(CControllerState, m_bRadioTrackSkip) == offsetof(MtaSaModernControllerState, radio_track_skip),
              "Controller ABI field offset mismatch: m_bRadioTrackSkip");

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
