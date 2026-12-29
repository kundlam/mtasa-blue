#pragma once

#include "MtaSaModernGameModuleClient.h"

/*
 * Converts the stable module C ABI controller snapshot to MTA's legacy
 * CControllerState value type. Calls are intended for the host's
 * on_pad_updated callback, after native CPad::UpdatePads and before gameplay.
 *
 * The adapter does not own the module client or the host pad.
 */
class CControllerState;

class MtaSaModernPadAdapter
{
public:
    explicit MtaSaModernPadAdapter(MtaSaModernGameModuleClient* client = nullptr) noexcept;

    void Attach(MtaSaModernGameModuleClient* client) noexcept;
    void Detach() noexcept;
    bool IsAvailable() const noexcept;

    MtaSaModernResult ReadCurrent(CControllerState* stateOut) const;
    MtaSaModernResult WriteCurrent(const CControllerState* state) const;
    MtaSaModernResult WritePrevious(const CControllerState* state) const;
    MtaSaModernResult SnapshotCurrentAsPrevious() const;
    MtaSaModernResult SetHornHistoryValue(bool active) const;

private:
    MtaSaModernGameModuleClient* m_client = nullptr;
};
