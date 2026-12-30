#include "../../Client/sdk/net/x64_bridge_pipe_win32.h"

int main(void)
{
    MtaNetBridgeWin32Pipe pipe;
    pipe.handle = INVALID_HANDLE_VALUE;
    return MtaNetBridgeWin32Read(&pipe, 0, 0) == 0 &&
           MtaNetBridgeWin32Write(&pipe, 0, 0) == 0 ? 0 : 1;
}
