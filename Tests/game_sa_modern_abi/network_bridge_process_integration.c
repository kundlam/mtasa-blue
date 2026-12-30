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

    return MtaNetBridgeWin32StopHelper(&helper, 2000) ? 0 : 5;
}
