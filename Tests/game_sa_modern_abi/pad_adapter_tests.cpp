#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif
#include <string.h>
#include "../../Client/sdk/game/CPad.h"
#include "MtaSaModernPadAdapter.h"

#include <cstdint>

namespace
{
MtaSaModernControllerState g_padState{};
MtaSaModernControllerState g_previousPadState{};
bool g_hornActive = false;

int32_t MTA_SAMODERN_GAME_MODULE_CALL GetPadState(
    MtaSaModernControllerState* stateOut)
{
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *stateOut = g_padState;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL SetPadState(
    const MtaSaModernControllerState* state)
{
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_padState = *state;
    return MTA_SAMODERN_OK;
}
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL SetPreviousPadState(
    const MtaSaModernControllerState* state)
{
    if (!state)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_previousPadState = *state;
    return MTA_SAMODERN_OK;
}

int32_t MTA_SAMODERN_GAME_MODULE_CALL SetHornState(int32_t active)
{
    if (active != 0 && active != 1)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    g_hornActive = active != 0;
    return MTA_SAMODERN_OK;
}

int main()
{
    MtaSaModernGameModuleClient client;
    MtaSaModernPadAdapter adapter(&client);
    if (adapter.IsAvailable())
        return 1;
    if (adapter.ReadCurrent(nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 2;

    CControllerState before{};
    if (adapter.ReadCurrent(&before) != MTA_SAMODERN_NOT_READY)
        return 3;

    MtaSaModernGameModuleApi api{};
    api.struct_size = sizeof(api);
    api.abi_version = MTA_SAMODERN_GAME_MODULE_ABI_VERSION;
    api.capabilities = MTA_SAMODERN_CAP_LOCAL_PAD_INPUT;
    api.get_local_pad_state = &GetPadState;
    api.set_local_pad_state = &SetPadState;
    api.set_local_pad_previous_state = &SetPreviousPadState;
    api.set_local_pad_horn_state = &SetHornState;

    MtaSaModernGameModuleApiError error = MTA_SAMODERN_GAME_MODULE_API_ERROR_NONE;
    if (!client.BindApi(&api, MTA_SAMODERN_CAP_LOCAL_PAD_INPUT, &error))
        return 4;
    if (!adapter.IsAvailable())
        return 5;

    CControllerState input{};
    input.LeftStickX = -127;
    input.LeftStickY = 64;
    input.RightShoulder1 = 255;
    input.ButtonCross = 255;
    input.m_bPedWalk = 1;

    if (adapter.WriteCurrent(&input) != MTA_SAMODERN_OK)
        return 6;

    CControllerState output{};
    if (adapter.ReadCurrent(&output) != MTA_SAMODERN_OK)
        return 7;
    if (output.LeftStickX != -127 || output.LeftStickY != 64 ||
        output.RightShoulder1 != 255 || output.ButtonCross != 255 ||
        output.m_bPedWalk != 1)
        return 8;

    if (adapter.SnapshotCurrentAsPrevious() != MTA_SAMODERN_OK)
        return 11;
    if (g_previousPadState.left_stick_x != -127 ||
        g_previousPadState.button_cross != 255)
        return 12;

    if (adapter.SetHornHistoryValue(true) != MTA_SAMODERN_OK ||
        !g_hornActive)
        return 13;
    if (adapter.SetHornHistoryValue(false) != MTA_SAMODERN_OK ||
        g_hornActive)
        return 14;

    if (adapter.WriteCurrent(nullptr) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 9;

    adapter.Detach();
    if (adapter.IsAvailable() ||
        adapter.ReadCurrent(&output) != MTA_SAMODERN_NOT_READY)
        return 10;

    return 0;
}
