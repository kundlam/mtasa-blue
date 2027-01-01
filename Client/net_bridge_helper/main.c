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


/*
 * Optional netc.dll preflight. This is deliberately not an initialization
 * path: InitNetInterface requires the real x86 Core/module ABI and must not
 * be called with a fabricated context. Setting MTA_NET_BRIDGE_NETC_PATH opts
 * into validating the exact DLL image and the two exports needed by Core.
 */
static int IsX86PeFile(const wchar_t* path)
{
    HANDLE file;
    IMAGE_DOS_HEADER dos;
    IMAGE_FILE_HEADER file_header;
    DWORD read_bytes = 0;
    DWORD signature = 0;
    LARGE_INTEGER offset;
    int valid;

    file = CreateFileW(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE)
        return 0;

    valid = ReadFile(file, &dos, sizeof(dos), &read_bytes, 0) &&
        read_bytes == sizeof(dos) && dos.e_magic == IMAGE_DOS_SIGNATURE &&
        dos.e_lfanew > 0;
    if (valid)
    {
        offset.QuadPart = dos.e_lfanew;
        valid = SetFilePointerEx(file, offset, 0, FILE_BEGIN) != FALSE;
    }
    if (valid)
        valid = ReadFile(file, &signature, sizeof(signature), &read_bytes, 0) &&
            read_bytes == sizeof(signature) && signature == IMAGE_NT_SIGNATURE;
    if (valid)
        valid = ReadFile(file, &file_header, sizeof(file_header), &read_bytes, 0) &&
            read_bytes == sizeof(file_header) &&
            file_header.Machine == IMAGE_FILE_MACHINE_I386;

    CloseHandle(file);
    return valid;
}

/* 1 = no opt-in or valid probe, 0 = explicit opt-in failed validation. */
static int ProbeOptionalNetcModule(HMODULE* module_out)
{
    wchar_t configured_path[32768];
    DWORD length;
    HMODULE module;

    *module_out = 0;
    SetLastError(ERROR_SUCCESS);
    length = GetEnvironmentVariableW(
        L"MTA_NET_BRIDGE_NETC_PATH", configured_path,
        (DWORD)(sizeof(configured_path) / sizeof(configured_path[0])));
    if (length == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND)
        return 1;
    if (length == 0 || length >=
        (DWORD)(sizeof(configured_path) / sizeof(configured_path[0])))
        return 0;

    if (!IsX86PeFile(configured_path))
        return 0;

    module = LoadLibraryW(configured_path);
    if (module == 0)
        return 0;

    if (GetProcAddress(module, "CheckCompatibility") == 0 ||
        GetProcAddress(module, "InitNetInterface") == 0)
    {
        FreeLibrary(module);
        return 0;
    }

    *module_out = module;
    return 1;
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
    HMODULE probed_netc_module = 0;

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

    if (!ProbeOptionalNetcModule(&probed_netc_module))
    {
        MtaNetBridgeWin32Close(&pipe);
        return 8;
    }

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
            if (probed_netc_module != 0)
                FreeLibrary(probed_netc_module);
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
    if (probed_netc_module != 0)
        FreeLibrary(probed_netc_module);
    return 0;
}
