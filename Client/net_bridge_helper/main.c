#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <stdint.h>
#include <wchar.h>
#include <stdlib.h>
#include <string.h>

#include "x64_bridge_pipe_win32.h"

#if defined(_WIN64)
#error "mta_net_bridge_helper must be compiled as x86/Win32"
#endif

#define HELPER_CONNECT_TIMEOUT_MS 15000u

static int ParsePipeArgument(int argc, wchar_t** argv, const wchar_t** pipe_name)
{
    int i;
    for (i = 1; i + 1 < argc; ++i)
    {
        if (wcscmp(argv[i], L"--pipe") == 0)
        {
            *pipe_name = argv[i + 1];
            return (*pipe_name)[0] != L'\0';
        }
    }
    return 0;
}

int wmain(int argc, wchar_t** argv)
{
    const wchar_t* pipe_name = 0;
    MtaNetBridgeWin32Pipe pipe;
    uint8_t nonce[8];
    MtaNetBridgeFrameHeader hello;
    MtaNetBridgeFrameHeader reply;
    uint8_t reply_payload[16];

    pipe.handle = INVALID_HANDLE_VALUE;
    if (!ParsePipeArgument(argc, argv, &pipe_name))
        return 2;

    if (BCryptGenRandom(0, nonce, sizeof(nonce), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        return 3;

    if (!MtaNetBridgeWin32Connect(&pipe, pipe_name, HELPER_CONNECT_TIMEOUT_MS))
        return 4;

    hello.magic = MTA_NET_BRIDGE_MAGIC;
    hello.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    hello.message_type = MTA_NET_BRIDGE_HELLO;
    hello.payload_size = sizeof(nonce);
    hello.flags = 0;
    hello.sequence = 1;

    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &pipe,
            &hello, nonce, sizeof(nonce)) != MTA_NET_BRIDGE_IO_OK)
    {
        MtaNetBridgeWin32Close(&pipe);
        return 5;
    }

    if (MtaNetBridgeReadFrame(MtaNetBridgeWin32Read, &pipe,
            &reply, reply_payload, sizeof(reply_payload)) != MTA_NET_BRIDGE_IO_OK ||
        reply.message_type != MTA_NET_BRIDGE_HELLO_REPLY ||
        reply.sequence != hello.sequence ||
        reply.payload_size != sizeof(reply_payload) ||
        memcmp(reply_payload, nonce, sizeof(nonce)) != 0)
    {
        MtaNetBridgeWin32Close(&pipe);
        return 6;
    }

    /* Handshake is complete. Keep the helper alive until SHUTDOWN arrives. */
    for (;;)
    {
        uint8_t payload[MTA_NET_BRIDGE_MAX_PAYLOAD];
        MtaNetBridgeFrameHeader request;
        MtaNetBridgeIoResult io = MtaNetBridgeReadFrame(
            MtaNetBridgeWin32Read, &pipe, &request,
            payload, sizeof(payload));
        if (io != MTA_NET_BRIDGE_IO_OK)
            break;
        if (request.message_type == MTA_NET_BRIDGE_SHUTDOWN)
            break;
        /* No network backend is loaded at this milestone. */
    }

    MtaNetBridgeWin32Close(&pipe);
    return 0;
}
