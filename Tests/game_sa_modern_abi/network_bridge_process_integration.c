#include <windows.h>
#include <wchar.h>

#include "../../Client/sdk/net/x64_bridge_process_win32.h"

int wmain(int argc, wchar_t** argv)
{
    MtaNetBridgeWin32Helper helper;
    int i;

    if (argc != 2 || argv[1] == 0 || argv[1][0] == L'\0')
        return 2;

    MtaNetBridgeWin32ResetHelper(&helper);
    if (!MtaNetBridgeWin32StartHelper(&helper, argv[1], 0, 5000))
        return 3;

    for (i = 0; i < 5; ++i)
    {
        if (!MtaNetBridgeWin32PingHelper(&helper, 1500))
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 4;
        }
        Sleep(20);
    }

    /* Simulate a helper crash and require a fresh process/session handshake. */
    if (!TerminateProcess(helper.process.hProcess, ERROR_PROCESS_ABORTED) ||
        WaitForSingleObject(helper.process.hProcess, 2000) != WAIT_OBJECT_0)
    {
        MtaNetBridgeWin32StopHelper(&helper, 1000);
        return 5;
    }

    if (MtaNetBridgeWin32EnsureHelper(&helper, argv[1], 0, 1500, 5000, 2) != 1 ||
        helper.state != MTA_NET_BRIDGE_CONNECTED ||
        helper.restart_count != 1)
    {
        MtaNetBridgeWin32StopHelper(&helper, 1000);
        return 6;
    }

    if (!MtaNetBridgeWin32PingHelper(&helper, 1500))
    {
        MtaNetBridgeWin32StopHelper(&helper, 1000);
        return 7;
    }

    return MtaNetBridgeWin32StopHelper(&helper, 2000) ? 0 : 8;
}
