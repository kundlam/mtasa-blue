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
    uint64_t session_nonce;
    uint64_t last_sequence = 1;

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

    session_nonce = MtaNetBridgeReadU64LE(reply_payload + 8);

    /*
     * Fake backend state. This deliberately does not load netc.dll: it proves
     * the wire contract and packet path before the proprietary ABI is added.
     */
    {
        int network_started = 0;
        uint8_t* payload = (uint8_t*)malloc(MTA_NET_BRIDGE_MAX_PAYLOAD);
        if (payload == 0)
        {
            MtaNetBridgeWin32Close(&pipe);
            return 7;
        }
        for (;;)
        {
            uint8_t result_payload[1];
            MtaNetBridgeFrameHeader request;
            MtaNetBridgeFrameHeader response;
            MtaNetBridgeIoResult io = MtaNetBridgeReadFrame(
                MtaNetBridgeWin32Read, &pipe, &request,
                payload, MTA_NET_BRIDGE_MAX_PAYLOAD);
            if (io != MTA_NET_BRIDGE_IO_OK || request.sequence <= last_sequence)
                break;
            last_sequence = request.sequence;

            if (request.message_type == MTA_NET_BRIDGE_SHUTDOWN &&
                request.payload_size == 0)
                break;

            response.magic = MTA_NET_BRIDGE_MAGIC;
            response.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
            response.flags = 0;
            response.sequence = request.sequence;

            if (request.message_type == MTA_NET_BRIDGE_PING &&
                request.payload_size == sizeof(session_nonce) &&
                MtaNetBridgeReadU64LE(payload) == session_nonce)
            {
                response.message_type = MTA_NET_BRIDGE_PONG;
                response.payload_size = sizeof(session_nonce);
                if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &pipe,
                        &response, payload, sizeof(session_nonce)) != MTA_NET_BRIDGE_IO_OK)
                    break;
                continue;
            }

            if (request.message_type == MTA_NET_BRIDGE_GET_NETWORK_STATE &&
                request.payload_size == 0)
            {
                uint8_t state_payload[2];
                state_payload[0] = 1; /* Fake helper is ready after handshake. */
                state_payload[1] = network_started ? 1 : 0;
                response.message_type = MTA_NET_BRIDGE_RESULT;
                response.payload_size = sizeof(state_payload);
                if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &pipe,
                        &response, state_payload, sizeof(state_payload)) != MTA_NET_BRIDGE_IO_OK)
                    break;
                continue;
            }

            if (request.message_type == MTA_NET_BRIDGE_SET_FAKE_LAG)
            {
                MtaNetBridgeFakeLag settings;
                if (!MtaNetBridgeDecodeFakeLag(
                        &settings, payload, request.payload_size))
                    break;
                result_payload[0] = 1;
                response.message_type = MTA_NET_BRIDGE_RESULT;
                response.payload_size = sizeof(result_payload);
                if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &pipe,
                        &response, result_payload, sizeof(result_payload)) != MTA_NET_BRIDGE_IO_OK)
                    break;
                continue;
            }

            if (request.message_type == MTA_NET_BRIDGE_START_NETWORK &&
                !network_started)
            {
                MtaNetBridgeStartNetwork start_request;
                if (!MtaNetBridgeDecodeStartNetwork(
                        &start_request, payload, request.payload_size))
                    break;
                network_started = 1;
                result_payload[0] = 1;
                response.message_type = MTA_NET_BRIDGE_RESULT;
                response.payload_size = sizeof(result_payload);
                if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &pipe,
                        &response, result_payload, sizeof(result_payload)) != MTA_NET_BRIDGE_IO_OK)
                    break;
                continue;
            }

            if (request.message_type == MTA_NET_BRIDGE_STOP_NETWORK &&
                request.payload_size == 0 && network_started)
            {
                network_started = 0;
                result_payload[0] = 1;
                response.message_type = MTA_NET_BRIDGE_RESULT;
                response.payload_size = sizeof(result_payload);
                if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &pipe,
                        &response, result_payload, sizeof(result_payload)) != MTA_NET_BRIDGE_IO_OK)
                    break;
                continue;
            }

            if (request.message_type == MTA_NET_BRIDGE_SEND_PACKET &&
                network_started && request.payload_size >= MTA_NET_BRIDGE_PACKET_METADATA_SIZE)
            {
                MtaNetBridgePacketMetadata metadata;
                if (!MtaNetBridgeDecodePacketMetadata(
                        &metadata, payload, request.payload_size))
                    break;
                response.message_type = MTA_NET_BRIDGE_PACKET_RECEIVED;
                response.payload_size = request.payload_size;
                if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &pipe,
                        &response, payload, request.payload_size) != MTA_NET_BRIDGE_IO_OK)
                    break;
                continue;
            }

            /* Unknown requests and invalid state transitions terminate safely. */
            break;
        }
        free(payload);
    }

    MtaNetBridgeWin32Close(&pipe);
    return 0;
}
