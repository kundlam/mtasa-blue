#pragma once

#include "MtaSaModernGameModuleClient.h"

/*
 * Bridges the host's post-CPad::UpdatePads callback into a typed, fixed-width
 * ABI controller-state handler. The handler executes on the host game thread.
 *
 * The bridge does not own the module client. Unregister it successfully
 * before destroying the bridge or unloading the module.
 */
using MtaSaModernPadUpdateHandler = void (*)(
    void* user,
    MtaSaModernControllerState* state,
    const MtaSaModernFrameInfo* frame);

class MtaSaModernInputBridge
{
public:
    explicit MtaSaModernInputBridge(
        MtaSaModernGameModuleClient* client = nullptr) noexcept;

    MtaSaModernInputBridge(const MtaSaModernInputBridge&) = delete;
    MtaSaModernInputBridge& operator=(const MtaSaModernInputBridge&) = delete;
    MtaSaModernInputBridge(MtaSaModernInputBridge&&) = delete;
    MtaSaModernInputBridge& operator=(MtaSaModernInputBridge&&) = delete;

    MtaSaModernResult Attach(MtaSaModernGameModuleClient* client) noexcept;
    MtaSaModernResult Register(
        MtaSaModernPadUpdateHandler handler,
        void* user);
    MtaSaModernResult Unregister();

    bool IsRegistered() const noexcept { return m_registered; }
    MtaSaModernResult GetLastCallbackResult() const noexcept { return m_lastResult; }

private:
    static void MTA_SAMODERN_CALL OnPadUpdated(
        void* user,
        const MtaSaModernFrameInfo* frame);

    void ProcessPadUpdate(const MtaSaModernFrameInfo* frame);

    MtaSaModernGameModuleClient* m_client = nullptr;
    MtaSaModernPadUpdateHandler m_handler = nullptr;
    void* m_user = nullptr;
    MtaSaModernResult m_lastResult = MTA_SAMODERN_NOT_READY;
    bool m_registered = false;
};
