/*
 * x64-side launcher and handshake for the x86 network bridge helper.
 * The helper is deliberately not started until the caller opts into this API.
 */
#pragma once

#ifndef _WIN32
#error "MTA network bridge process launcher requires Windows"
#endif

#if !defined(_WIN64)
#error "This launcher is for the x64 MTA host only"
#endif

#include <windows.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>

#include "x64_bridge_pipe_win32.h"

#pragma comment(lib, "bcrypt.lib")

/* Reject an accidental x64 or non-PE helper before CreateProcessW. */
static inline int MtaNetBridgeWin32IsX86PeImage(const wchar_t* path)
{
    HANDLE file;
    IMAGE_DOS_HEADER dos;
    IMAGE_FILE_HEADER file_header;
    DWORD read_bytes = 0;
    DWORD signature = 0;
    LARGE_INTEGER offset;
    int valid;

    if (path == 0 || path[0] == L'\0')
        return 0;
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

typedef enum MtaNetBridgeWin32State
{
    MTA_NET_BRIDGE_STOPPED = 0,
    MTA_NET_BRIDGE_STARTING = 1,
    MTA_NET_BRIDGE_CONNECTED = 2,
    MTA_NET_BRIDGE_DEGRADED = 3,
    MTA_NET_BRIDGE_STOPPING = 4,
    MTA_NET_BRIDGE_FAILED = 5
} MtaNetBridgeWin32State;

typedef struct MtaNetBridgeWin32Helper
{
    MtaNetBridgeWin32Pipe pipe;
    PROCESS_INFORMATION process;
    uint64_t session_nonce;
    uint64_t next_sequence;
    int connected;
    MtaNetBridgeWin32State state;
    uint32_t restart_count;
} MtaNetBridgeWin32Helper;

static inline void MtaNetBridgeWin32ResetHelper(MtaNetBridgeWin32Helper* helper)
{
    if (helper == 0)
        return;
    helper->pipe.handle = INVALID_HANDLE_VALUE;
    helper->process.hProcess = 0;
    helper->process.hThread = 0;
    helper->process.dwProcessId = 0;
    helper->process.dwThreadId = 0;
    helper->session_nonce = 0;
    helper->next_sequence = 1;
    helper->connected = 0;
    helper->state = MTA_NET_BRIDGE_STOPPED;
    helper->restart_count = 0;
}

/*
 * Creates the pipe, launches the x86 helper and completes HELLO negotiation.
 * helper_path must point to the separately built Win32 executable.
 */
static inline int MtaNetBridgeWin32StartHelper(
    MtaNetBridgeWin32Helper* helper,
    const wchar_t* helper_path,
    LPSECURITY_ATTRIBUTES security_attributes,
    uint32_t startup_timeout_ms)
{
    wchar_t pipe_name[160];
    wchar_t command_line[32768];
    uint8_t reply_payload[16];
    MtaNetBridgeFrameHeader hello;
    MtaNetBridgeFrameHeader hello_reply;

    if (helper == 0)
        return 0;
    if (helper_path == 0 || helper_path[0] == L'\0' ||
        !MtaNetBridgeWin32IsX86PeImage(helper_path))
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_FAILED;
        return 0;
    }

    MtaNetBridgeWin32ResetHelper(helper);
    helper->state = MTA_NET_BRIDGE_STARTING;
    _snwprintf_s(pipe_name, (sizeof(pipe_name) / sizeof(pipe_name[0])), _TRUNCATE,
        L"\\\\.\\pipe\\MtaNetBridge-%lu-%llu",
        GetCurrentProcessId(), (unsigned long long)GetTickCount64());

    if (!MtaNetBridgeWin32CreateServer(
            &helper->pipe, pipe_name, security_attributes))
    {
        helper->state = MTA_NET_BRIDGE_FAILED;
        return 0;
    }

    _snwprintf_s(command_line, (sizeof(command_line) / sizeof(command_line[0])), _TRUNCATE,
        L"\"%s\" --pipe \"%s\"", helper_path, pipe_name);

    {
        STARTUPINFOW startup;
        ZeroMemory(&startup, sizeof(startup));
        startup.cb = sizeof(startup);
        if (!CreateProcessW(helper_path, command_line, 0, 0, FALSE,
                CREATE_NO_WINDOW, 0, 0, &startup, &helper->process))
        {
            MtaNetBridgeWin32Close(&helper->pipe);
            helper->state = MTA_NET_BRIDGE_FAILED;
            return 0;
        }
    }

    /* ConnectNamedPipe is released when the helper connects or exits. */
    if (!MtaNetBridgeWin32AcceptTimeout(
            &helper->pipe, helper->process.hProcess, startup_timeout_ms))
        goto fail;

    if (MtaNetBridgeWin32ReadFrameTimeout(&helper->pipe, helper->process.hProcess,
            &hello, reply_payload, sizeof(reply_payload), startup_timeout_ms) != MTA_NET_BRIDGE_IO_OK ||
        hello.message_type != MTA_NET_BRIDGE_HELLO ||
        hello.sequence != 1 ||
        hello.payload_size != 8u)
        goto fail;

    if (BCryptGenRandom(0, reply_payload + 8, 8,
            BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        goto fail;

    /* The helper's nonce is echoed to bind the reply to this connection. */
    hello_reply.magic = MTA_NET_BRIDGE_MAGIC;
    hello_reply.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    hello_reply.message_type = MTA_NET_BRIDGE_HELLO_REPLY;
    hello_reply.payload_size = sizeof(reply_payload);
    hello_reply.flags = 0;
    hello_reply.sequence = 1;
    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &helper->pipe,
            &hello_reply, reply_payload, sizeof(reply_payload)) != MTA_NET_BRIDGE_IO_OK)
        goto fail;

    helper->session_nonce = MtaNetBridgeReadU64LE(reply_payload + 8);
    helper->next_sequence = 2;
    helper->connected = 1;
    helper->state = MTA_NET_BRIDGE_CONNECTED;
    return 1;

fail:
    MtaNetBridgeWin32Close(&helper->pipe);
    if (helper->process.hProcess != 0)
    {
        TerminateProcess(helper->process.hProcess, ERROR_PROCESS_ABORTED);
        WaitForSingleObject(helper->process.hProcess, startup_timeout_ms);
    }
    if (helper->process.hThread != 0)
        CloseHandle(helper->process.hThread);
    if (helper->process.hProcess != 0)
        CloseHandle(helper->process.hProcess);
    MtaNetBridgeWin32ResetHelper(helper);
    helper->state = MTA_NET_BRIDGE_FAILED;
    return 0;
}


/* Returns nonzero only when the helper answers the current session heartbeat. */
static inline int MtaNetBridgeWin32PingHelper(
    MtaNetBridgeWin32Helper* helper,
    uint32_t timeout_ms)
{
    uint8_t payload[8];
    uint8_t response_payload[8];
    MtaNetBridgeFrameHeader ping;
    MtaNetBridgeFrameHeader pong;

    if (helper == 0 || !helper->connected ||
        helper->state != MTA_NET_BRIDGE_CONNECTED ||
        helper->process.hProcess == 0)
        return 0;
    if (WaitForSingleObject(helper->process.hProcess, 0) != WAIT_TIMEOUT)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }

    MtaNetBridgeWriteU64LE(payload, helper->session_nonce);
    ping.magic = MTA_NET_BRIDGE_MAGIC;
    ping.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    ping.message_type = MTA_NET_BRIDGE_PING;
    ping.payload_size = sizeof(payload);
    ping.flags = 0;
    ping.sequence = helper->next_sequence++;

    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &helper->pipe,
            &ping, payload, sizeof(payload)) != MTA_NET_BRIDGE_IO_OK)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }

    if (MtaNetBridgeWin32ReadFrameTimeout(
            &helper->pipe, helper->process.hProcess,
            &pong, response_payload, sizeof(response_payload),
            timeout_ms) != MTA_NET_BRIDGE_IO_OK)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }

    if (pong.message_type == MTA_NET_BRIDGE_PONG &&
        pong.sequence == ping.sequence &&
        pong.payload_size == sizeof(response_payload) &&
        MtaNetBridgeReadU64LE(response_payload) == helper->session_nonce)
        return 1;

    helper->connected = 0;
    helper->state = MTA_NET_BRIDGE_DEGRADED;
    return 0;
}

static inline int MtaNetBridgeWin32StopHelper(
    MtaNetBridgeWin32Helper* helper,
    uint32_t shutdown_timeout_ms);

/*
 * Keeps a healthy helper, otherwise reaps the failed process and performs a
 * bounded fresh handshake. A new process always receives a new session token
 * and sequence space. At most max_attempts launches are made per call.
 */
static inline int MtaNetBridgeWin32EnsureHelper(
    MtaNetBridgeWin32Helper* helper,
    const wchar_t* helper_path,
    LPSECURITY_ATTRIBUTES security_attributes,
    uint32_t heartbeat_timeout_ms,
    uint32_t startup_timeout_ms,
    uint32_t max_attempts)
{
    uint32_t attempt;
    uint32_t previous_restarts;
    if (helper == 0 || helper_path == 0 || max_attempts == 0)
        return 0;
    previous_restarts = helper->restart_count;

    if (helper->connected && MtaNetBridgeWin32PingHelper(helper, heartbeat_timeout_ms))
        return 1;

    if (helper->process.hProcess != 0 || helper->pipe.handle != INVALID_HANDLE_VALUE)
        MtaNetBridgeWin32StopHelper(helper, 250);

    helper->state = MTA_NET_BRIDGE_DEGRADED;
    for (attempt = 0; attempt < max_attempts; ++attempt)
    {
        if (MtaNetBridgeWin32StartHelper(helper, helper_path,
                security_attributes, startup_timeout_ms))
        {
            helper->restart_count = previous_restarts + 1;
            return 1;
        }
        helper->state = MTA_NET_BRIDGE_FAILED;
        if (attempt + 1 < max_attempts)
            Sleep(100u * (attempt + 1));
    }
    return 0;
}

/*
 * Exercise the fake backend lifecycle. RESULT payload byte zero means success.
 * The packet echo is bounded by caller capacity and preserves request sequence.
 */
static inline int MtaNetBridgeWin32FakeGetNetworkState(
    MtaNetBridgeWin32Helper* helper,
    int* is_ready,
    int* is_connected)
{
    MtaNetBridgeFrameHeader request, response;
    uint8_t state_payload[2] = { 0, 0 };
    if (helper == 0 || !helper->connected ||
        helper->state != MTA_NET_BRIDGE_CONNECTED ||
        is_ready == 0 || is_connected == 0)
        return 0;
    request.magic = MTA_NET_BRIDGE_MAGIC;
    request.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    request.message_type = MTA_NET_BRIDGE_GET_NETWORK_STATE;
    request.payload_size = 0;
    request.flags = 0;
    request.sequence = helper->next_sequence++;
    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &helper->pipe,
            &request, 0, 0) != MTA_NET_BRIDGE_IO_OK ||
        MtaNetBridgeWin32ReadFrameTimeout(&helper->pipe, helper->process.hProcess,
            &response, state_payload, sizeof(state_payload), 1500) != MTA_NET_BRIDGE_IO_OK)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }
    if (response.message_type != MTA_NET_BRIDGE_RESULT ||
        response.sequence != request.sequence || response.payload_size != 2 ||
        state_payload[0] > 1 || state_payload[1] > 1)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }
    *is_ready = state_payload[0] != 0;
    *is_connected = state_payload[1] != 0;
    return 1;
}

static inline int MtaNetBridgeWin32FakeSetLag(
    MtaNetBridgeWin32Helper* helper,
    const MtaNetBridgeFakeLag* settings)
{
    MtaNetBridgeFrameHeader request, response;
    uint8_t payload[MTA_NET_BRIDGE_FAKE_LAG_PAYLOAD_SIZE];
    uint8_t result = 0;
    if (helper == 0 || !helper->connected ||
        helper->state != MTA_NET_BRIDGE_CONNECTED ||
        !MtaNetBridgeEncodeFakeLag(payload, sizeof(payload), settings))
        return 0;
    request.magic = MTA_NET_BRIDGE_MAGIC;
    request.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    request.message_type = MTA_NET_BRIDGE_SET_FAKE_LAG;
    request.payload_size = sizeof(payload);
    request.flags = 0;
    request.sequence = helper->next_sequence++;
    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &helper->pipe,
            &request, payload, sizeof(payload)) != MTA_NET_BRIDGE_IO_OK ||
        MtaNetBridgeWin32ReadFrameTimeout(&helper->pipe, helper->process.hProcess,
            &response, &result, sizeof(result), 1500) != MTA_NET_BRIDGE_IO_OK)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }
    if (response.message_type == MTA_NET_BRIDGE_RESULT &&
        response.sequence == request.sequence && response.payload_size == 1 &&
        result == 1)
        return 1;
    helper->connected = 0;
    helper->state = MTA_NET_BRIDGE_DEGRADED;
    return 0;
}

static inline int MtaNetBridgeWin32FakeNetworkStartAt(
    MtaNetBridgeWin32Helper* helper,
    const char* host,
    uint16_t port,
    uint8_t packet_tag)
{
    MtaNetBridgeFrameHeader request, response;
    uint8_t payload[MTA_NET_BRIDGE_START_FIXED_SIZE + MTA_NET_BRIDGE_MAX_HOST_BYTES];
    uint32_t payload_size = 0;
    uint8_t result = 0;
    if (helper == 0 || !helper->connected ||
        helper->state != MTA_NET_BRIDGE_CONNECTED ||
        !MtaNetBridgeEncodeStartNetwork(payload, sizeof(payload),
            host, port, packet_tag, &payload_size))
        return 0;
    request.magic = MTA_NET_BRIDGE_MAGIC;
    request.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    request.message_type = MTA_NET_BRIDGE_START_NETWORK;
    request.payload_size = payload_size;
    request.flags = 0;
    request.sequence = helper->next_sequence++;
    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &helper->pipe,
            &request, payload, payload_size) != MTA_NET_BRIDGE_IO_OK ||
        MtaNetBridgeWin32ReadFrameTimeout(&helper->pipe, helper->process.hProcess,
            &response, &result, sizeof(result), 1500) != MTA_NET_BRIDGE_IO_OK)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }
    if (response.message_type == MTA_NET_BRIDGE_RESULT &&
        response.sequence == request.sequence && response.payload_size == 1 &&
        result == 1)
        return 1;
    helper->connected = 0;
    helper->state = MTA_NET_BRIDGE_DEGRADED;
    return 0;
}

static inline int MtaNetBridgeWin32FakeNetworkStart(MtaNetBridgeWin32Helper* helper)
{
    return MtaNetBridgeWin32FakeNetworkStartAt(helper, "127.0.0.1", 22003, 0);
}

static inline int MtaNetBridgeWin32FakeNetworkStop(MtaNetBridgeWin32Helper* helper)
{
    MtaNetBridgeFrameHeader request, response;
    uint8_t result = 0;
    if (helper == 0 || !helper->connected ||
        helper->state != MTA_NET_BRIDGE_CONNECTED)
        return 0;
    request.magic = MTA_NET_BRIDGE_MAGIC;
    request.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    request.message_type = MTA_NET_BRIDGE_STOP_NETWORK;
    request.payload_size = 0;
    request.flags = 0;
    request.sequence = helper->next_sequence++;
    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &helper->pipe,
            &request, 0, 0) != MTA_NET_BRIDGE_IO_OK ||
        MtaNetBridgeWin32ReadFrameTimeout(&helper->pipe, helper->process.hProcess,
            &response, &result, sizeof(result), 1500) != MTA_NET_BRIDGE_IO_OK)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }
    if (response.message_type == MTA_NET_BRIDGE_RESULT &&
        response.sequence == request.sequence && response.payload_size == 1 &&
        result == 1)
        return 1;
    helper->connected = 0;
    helper->state = MTA_NET_BRIDGE_DEGRADED;
    return 0;
}

static inline int MtaNetBridgeWin32FakeSendPacket(
    MtaNetBridgeWin32Helper* helper,
    const uint8_t* packet,
    uint32_t packet_size,
    uint8_t* received,
    uint32_t received_capacity)
{
    MtaNetBridgeFrameHeader request, response;
    if (helper == 0 || !helper->connected ||
        helper->state != MTA_NET_BRIDGE_CONNECTED ||
        packet == 0 || packet_size == 0 ||
        packet_size > MTA_NET_BRIDGE_MAX_PAYLOAD ||
        received == 0 || received_capacity < packet_size)
        return 0;
    request.magic = MTA_NET_BRIDGE_MAGIC;
    request.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    request.message_type = MTA_NET_BRIDGE_SEND_PACKET;
    request.payload_size = packet_size;
    request.flags = 0;
    request.sequence = helper->next_sequence++;
    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &helper->pipe,
            &request, packet, packet_size) != MTA_NET_BRIDGE_IO_OK ||
        MtaNetBridgeWin32ReadFrameTimeout(&helper->pipe, helper->process.hProcess,
            &response, received, received_capacity, 1500) != MTA_NET_BRIDGE_IO_OK)
    {
        helper->connected = 0;
        helper->state = MTA_NET_BRIDGE_DEGRADED;
        return 0;
    }
    if (response.message_type == MTA_NET_BRIDGE_PACKET_RECEIVED &&
        response.sequence == request.sequence &&
        response.payload_size == packet_size)
        return 1;
    helper->connected = 0;
    helper->state = MTA_NET_BRIDGE_DEGRADED;
    return 0;
}

/*
 * Send a packet using the canonical metadata prefix followed by packed bits.
 * The fake backend echoes the complete wire payload for round-trip testing.
 */
static inline int MtaNetBridgeWin32FakeSendPacketWithMetadata(
    MtaNetBridgeWin32Helper* helper,
    const MtaNetBridgePacketMetadata* metadata,
    const uint8_t* packet_data,
    uint32_t packet_data_size,
    uint8_t* received_data,
    uint32_t received_capacity)
{
    uint8_t* payload;
    uint8_t* response_payload;
    uint32_t payload_size;
    MtaNetBridgePacketMetadata echoed;
    int success = 0;

    if (helper == 0 || metadata == 0 || packet_data == 0 ||
        received_data == 0 || packet_data_size == 0 ||
        packet_data_size > MTA_NET_BRIDGE_MAX_PAYLOAD -
            MTA_NET_BRIDGE_PACKET_METADATA_SIZE ||
        received_capacity < packet_data_size)
        return 0;

    payload_size = MTA_NET_BRIDGE_PACKET_METADATA_SIZE + packet_data_size;
    payload = (uint8_t*)malloc(payload_size);
    response_payload = (uint8_t*)malloc(payload_size);
    if (payload == 0 || response_payload == 0)
        goto cleanup;

    if (!MtaNetBridgeEncodePacketMetadata(payload,
            payload_size, metadata))
        goto cleanup;

    if ((metadata->bit_count + 7u) / 8u != packet_data_size)
        goto cleanup;

    memcpy(payload + MTA_NET_BRIDGE_PACKET_METADATA_SIZE,
        packet_data, packet_data_size);
    if (!MtaNetBridgeWin32FakeSendPacket(helper, payload, payload_size,
            response_payload, payload_size))
        goto cleanup;

    if (!MtaNetBridgeDecodePacketMetadata(&echoed,
            response_payload, payload_size) ||
        echoed.packet_id != metadata->packet_id ||
        echoed.priority != metadata->priority ||
        echoed.reliability != metadata->reliability ||
        echoed.ordering != metadata->ordering ||
        echoed.bit_count != metadata->bit_count ||
        echoed.bitstream_version != metadata->bitstream_version)
        goto cleanup;

    memcpy(received_data,
        response_payload + MTA_NET_BRIDGE_PACKET_METADATA_SIZE,
        packet_data_size);
    success = 1;

cleanup:
    free(payload);
    free(response_payload);
    return success;
}

/* Sends SHUTDOWN, waits, and forcibly reaps a helper that ignores it. */
static inline int MtaNetBridgeWin32StopHelper(
    MtaNetBridgeWin32Helper* helper,
    uint32_t shutdown_timeout_ms)
{
    int graceful = 0;
    DWORD wait_result;
    MtaNetBridgeFrameHeader shutdown;

    if (helper == 0)
        return 0;

    if (helper->connected)
    {
        helper->state = MTA_NET_BRIDGE_STOPPING;
        shutdown.magic = MTA_NET_BRIDGE_MAGIC;
        shutdown.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
        shutdown.message_type = MTA_NET_BRIDGE_SHUTDOWN;
        shutdown.payload_size = 0;
        shutdown.flags = 0;
        shutdown.sequence = helper->next_sequence++;
        graceful = MtaNetBridgeWriteFrame(
            MtaNetBridgeWin32Write, &helper->pipe,
            &shutdown, 0, 0) == MTA_NET_BRIDGE_IO_OK;
    }

    if (helper->process.hProcess != 0)
    {
        wait_result = WaitForSingleObject(
            helper->process.hProcess, shutdown_timeout_ms);
        if (wait_result != WAIT_OBJECT_0)
        {
            TerminateProcess(helper->process.hProcess, ERROR_PROCESS_ABORTED);
            WaitForSingleObject(helper->process.hProcess, INFINITE);
            graceful = 0;
        }
        CloseHandle(helper->process.hProcess);
    }
    if (helper->process.hThread != 0)
        CloseHandle(helper->process.hThread);

    MtaNetBridgeWin32Close(&helper->pipe);
    MtaNetBridgeWin32ResetHelper(helper);
    return graceful;
}
