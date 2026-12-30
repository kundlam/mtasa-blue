#include "../../Client/sdk/net/x64_bridge_process_win32.h"

int main(void)
{
    MtaNetBridgeWin32Helper helper;
    MtaNetBridgeWin32ResetHelper(&helper);
    return helper.pipe.handle == INVALID_HANDLE_VALUE &&
           helper.process.hProcess == 0 && !helper.connected ? 0 : 1;
}
