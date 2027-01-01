#include <windows.h>
#include <wchar.h>
#include <string.h>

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

    {
        int ready = 0;
        int connected = 1;
        if (!MtaNetBridgeWin32FakeGetNetworkState(&helper, &ready, &connected) ||
            !ready || connected)
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 5;
        }
    }

    {
        MtaNetBridgeFakeLag fake_lag = { 25, 80, 20, 512 };
        if (!MtaNetBridgeWin32FakeSetLag(&helper, &fake_lag))
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 6;
        }
    }

    {
        static const uint8_t packet[] = {
            0x4d, 0x54, 0x41, 0x2d, 0x78, 0x36, 0x34, 0x2d,
            0x65, 0x63, 0x68, 0x6f, 0x00, 0x7f, 0x80, 0xff
        };
        uint8_t received[sizeof(packet)];
        uint8_t too_small[sizeof(packet) - 1];
        MtaNetBridgePacketMetadata metadata = { 73, 0, 3, 2, 128, 0x30 };
        if (MtaNetBridgeWin32FakeNetworkStartAt(&helper, "bad host", 22003, 1) ||
            MtaNetBridgeWin32FakeNetworkStartAt(&helper, "127.0.0.1", 0, 1) ||
            MtaNetBridgeWin32FakeNetworkStartAt(&helper, "127.0.0.1", 22003, 2))
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 7;
        }
        if (!MtaNetBridgeWin32FakeNetworkStartAt(&helper, "127.0.0.1", 22003, 1))
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 8;
        }
        {
            int ready = 0;
            int connected = 0;
            if (!MtaNetBridgeWin32FakeGetNetworkState(&helper, &ready, &connected) ||
                !ready || !connected)
            {
                MtaNetBridgeWin32StopHelper(&helper, 1000);
                return 9;
            }
        }
        /* Reject empty, oversized and undersized-buffer requests locally. */
        if (MtaNetBridgeWin32FakeSendPacket(&helper, packet, 0,
                received, sizeof(received)) ||
            MtaNetBridgeWin32FakeSendPacket(&helper, packet,
                MTA_NET_BRIDGE_MAX_PAYLOAD + 1u, received,
                MTA_NET_BRIDGE_MAX_PAYLOAD + 1u) ||
            MtaNetBridgeWin32FakeSendPacket(&helper, packet, sizeof(packet),
                too_small, sizeof(too_small)))
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 10;
        }
        if (!MtaNetBridgeWin32FakeSendPacketWithMetadata(&helper, &metadata,
                packet, sizeof(packet), received, sizeof(received)) ||
            memcmp(packet, received, sizeof(packet)) != 0)
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 11;
        }
        metadata.packet_id = MTA_NET_BRIDGE_INVALID_PACKET_ID;
        if (MtaNetBridgeWin32FakeSendPacketWithMetadata(&helper, &metadata,
                packet, sizeof(packet), received, sizeof(received)))
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 12;
        }
        metadata.packet_id = 73;
        metadata.priority = MTA_NET_BRIDGE_PACKET_PRIORITY_COUNT;
        if (MtaNetBridgeWin32FakeSendPacketWithMetadata(&helper, &metadata,
                packet, sizeof(packet), received, sizeof(received)))
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 13;
        }
        if (!MtaNetBridgeWin32FakeNetworkStop(&helper))
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 14;
        }
        {
            int ready = 0;
            int connected = 1;
            if (!MtaNetBridgeWin32FakeGetNetworkState(&helper, &ready, &connected) ||
                !ready || connected)
            {
                MtaNetBridgeWin32StopHelper(&helper, 1000);
                return 15;
            }
        }
    }

    /* Simulate a helper crash and require a fresh process/session handshake. */
    if (!TerminateProcess(helper.process.hProcess, ERROR_PROCESS_ABORTED) ||
        WaitForSingleObject(helper.process.hProcess, 2000) != WAIT_OBJECT_0)
    {
        MtaNetBridgeWin32StopHelper(&helper, 1000);
        return 16;
    }

    if (MtaNetBridgeWin32EnsureHelper(&helper, argv[1], 0, 1500, 5000, 2) != 1 ||
        helper.state != MTA_NET_BRIDGE_CONNECTED ||
        helper.restart_count != 1)
    {
        MtaNetBridgeWin32StopHelper(&helper, 1000);
        return 17;
    }

    if (!MtaNetBridgeWin32PingHelper(&helper, 1500))
    {
        MtaNetBridgeWin32StopHelper(&helper, 1000);
        return 18;
    }

    {
        int ready = 0;
        int connected = 1;
        if (!MtaNetBridgeWin32FakeGetNetworkState(&helper, &ready, &connected) ||
            !ready || connected)
        {
            MtaNetBridgeWin32StopHelper(&helper, 1000);
            return 19;
        }
    }

    return MtaNetBridgeWin32StopHelper(&helper, 2000) ? 0 : 19;
}
