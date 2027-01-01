/*
 * Win32 byte-mode named-pipe adapter for the x64 network bridge.
 * This is a control-channel transport; do not use it for the high-rate
 * packet path. The caller owns process startup and pipe-name authentication.
 */
#pragma once

#ifndef _WIN32
#error "MTA network bridge named-pipe adapter requires Windows"
#endif

#include <windows.h>
#include <stdint.h>
#include "x64_bridge_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MtaNetBridgeWin32Pipe
{
    HANDLE handle;
} MtaNetBridgeWin32Pipe;

static inline uint32_t MtaNetBridgeWin32Read(
    void* context, uint8_t* buffer, uint32_t requested)
{
    MtaNetBridgeWin32Pipe* pipe = (MtaNetBridgeWin32Pipe*)context;
    DWORD transferred = 0;
    if (pipe == 0 || pipe->handle == INVALID_HANDLE_VALUE ||
        pipe->handle == 0 || buffer == 0 || requested == 0)
        return 0;
    if (!ReadFile(pipe->handle, buffer, (DWORD)requested, &transferred, 0))
        return 0;
    return (uint32_t)transferred;
}

static inline uint32_t MtaNetBridgeWin32Write(
    void* context, uint8_t* buffer, uint32_t requested)
{
    MtaNetBridgeWin32Pipe* pipe = (MtaNetBridgeWin32Pipe*)context;
    DWORD transferred = 0;
    if (pipe == 0 || pipe->handle == INVALID_HANDLE_VALUE ||
        pipe->handle == 0 || buffer == 0 || requested == 0)
        return 0;
    if (!WriteFile(pipe->handle, buffer, (DWORD)requested, &transferred, 0))
        return 0;
    return (uint32_t)transferred;
}

/* Creates one local-only byte-mode server endpoint. */
static inline int MtaNetBridgeWin32CreateServer(
    MtaNetBridgeWin32Pipe* pipe,
    const wchar_t* pipe_name,
    LPSECURITY_ATTRIBUTES security_attributes)
{
    if (pipe == 0 || pipe_name == 0 || pipe_name[0] == L'\0')
        return 0;
    pipe->handle = CreateNamedPipeW(
        pipe_name,
        PIPE_ACCESS_DUPLEX,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT |
            PIPE_REJECT_REMOTE_CLIENTS,
        1,
        65536,
        65536,
        0,
        security_attributes);
    return pipe->handle != INVALID_HANDLE_VALUE;
}

/* Accepts the client; handles the client-connect-before-accept race. */
static inline int MtaNetBridgeWin32Accept(MtaNetBridgeWin32Pipe* pipe)
{
    BOOL connected;
    if (pipe == 0 || pipe->handle == INVALID_HANDLE_VALUE ||
        pipe->handle == 0)
        return 0;
    connected = ConnectNamedPipe(pipe->handle, 0);
    return connected || GetLastError() == ERROR_PIPE_CONNECTED;
}

/* Accepts a client with a deadline and notices early helper exit. */
static inline int MtaNetBridgeWin32AcceptTimeout(
    MtaNetBridgeWin32Pipe* pipe,
    HANDLE helper_process,
    uint32_t timeout_ms)
{
    DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
    ULONGLONG deadline;
    if (pipe == 0 || pipe->handle == INVALID_HANDLE_VALUE ||
        pipe->handle == 0)
        return 0;
    if (!SetNamedPipeHandleState(pipe->handle, &mode, 0, 0))
        return 0;

    deadline = GetTickCount64() + timeout_ms;
    for (;;)
    {
        BOOL connected = ConnectNamedPipe(pipe->handle, 0);
        DWORD connect_error = connected ? ERROR_SUCCESS : GetLastError();
        if (connected || connect_error == ERROR_PIPE_CONNECTED)
        {
            mode = PIPE_READMODE_BYTE | PIPE_WAIT;
            return SetNamedPipeHandleState(pipe->handle, &mode, 0, 0) != FALSE;
        }

        if (connect_error != ERROR_PIPE_LISTENING)
            return 0;
        if (helper_process != 0 &&
            WaitForSingleObject(helper_process, 0) == WAIT_OBJECT_0)
            return 0;
        if (GetTickCount64() >= deadline)
            return 0;
        Sleep(10);
    }
}

/* Opens an existing local endpoint, waiting at most timeout_ms. */
static inline int MtaNetBridgeWin32Connect(
    MtaNetBridgeWin32Pipe* pipe,
    const wchar_t* pipe_name,
    uint32_t timeout_ms)
{
    if (pipe == 0 || pipe_name == 0 || pipe_name[0] == L'\0')
        return 0;
    pipe->handle = INVALID_HANDLE_VALUE;
    if (!WaitNamedPipeW(pipe_name, (DWORD)timeout_ms))
        return 0;
    pipe->handle = CreateFileW(
        pipe_name, GENERIC_READ | GENERIC_WRITE, 0, 0,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (pipe->handle == INVALID_HANDLE_VALUE)
        return 0;
    return 1;
}

static inline void MtaNetBridgeWin32Close(MtaNetBridgeWin32Pipe* pipe)
{
    if (pipe != 0 && pipe->handle != INVALID_HANDLE_VALUE &&
        pipe->handle != 0)
    {
        CloseHandle(pipe->handle);
        pipe->handle = INVALID_HANDLE_VALUE;
    }
}

/*
 * Wait until a complete frame is buffered without blocking forever in
 * ReadFile. A timeout or helper exit leaves the caller to close the pipe.
 */
static inline MtaNetBridgeIoResult MtaNetBridgeWin32ReadFrameTimeout(
    MtaNetBridgeWin32Pipe* pipe,
    HANDLE peer_process,
    MtaNetBridgeFrameHeader* header,
    uint8_t* payload,
    uint32_t payload_capacity,
    uint32_t timeout_ms)
{
    uint8_t wire_header[MTA_NET_BRIDGE_WIRE_HEADER_SIZE];
    MtaNetBridgeFrameHeader decoded;
    DWORD available = 0;
    ULONGLONG deadline;
    MtaNetBridgeIoResult result;

    if (pipe == 0 || pipe->handle == INVALID_HANDLE_VALUE ||
        pipe->handle == 0 || header == 0)
        return MTA_NET_BRIDGE_IO_INVALID_ARGUMENT;

    deadline = GetTickCount64() + timeout_ms;
    for (;;)
    {
        if (!PeekNamedPipe(pipe->handle, 0, 0, 0, &available, 0))
            return MTA_NET_BRIDGE_IO_TRANSPORT_ERROR;
        if (available >= MTA_NET_BRIDGE_WIRE_HEADER_SIZE)
            break;
        if (peer_process != 0 &&
            WaitForSingleObject(peer_process, 0) == WAIT_OBJECT_0)
            return MTA_NET_BRIDGE_IO_TRANSPORT_ERROR;
        if (GetTickCount64() >= deadline)
            return MTA_NET_BRIDGE_IO_TRANSPORT_ERROR;
        Sleep(5);
    }

    result = MtaNetBridgeReadExact(
        MtaNetBridgeWin32Read, pipe, wire_header,
        MTA_NET_BRIDGE_WIRE_HEADER_SIZE);
    if (result != MTA_NET_BRIDGE_IO_OK)
        return result;
    if (!MtaNetBridgeDecodeHeader(
            &decoded, wire_header, MTA_NET_BRIDGE_WIRE_HEADER_SIZE))
        return MTA_NET_BRIDGE_IO_INVALID_HEADER;
    if (decoded.payload_size > payload_capacity ||
        (decoded.payload_size != 0 && payload == 0))
        return MTA_NET_BRIDGE_IO_BUFFER_TOO_SMALL;

    while (decoded.payload_size != 0)
    {
        if (!PeekNamedPipe(pipe->handle, 0, 0, 0, &available, 0))
            return MTA_NET_BRIDGE_IO_TRANSPORT_ERROR;
        if (available >= decoded.payload_size)
            break;
        if (peer_process != 0 &&
            WaitForSingleObject(peer_process, 0) == WAIT_OBJECT_0)
            return MTA_NET_BRIDGE_IO_TRANSPORT_ERROR;
        if (GetTickCount64() >= deadline)
            return MTA_NET_BRIDGE_IO_TRANSPORT_ERROR;
        Sleep(5);
    }

    if (decoded.payload_size != 0)
    {
        result = MtaNetBridgeReadExact(
            MtaNetBridgeWin32Read, pipe, payload, decoded.payload_size);
        if (result != MTA_NET_BRIDGE_IO_OK)
            return result;
    }

    *header = decoded;
    return MTA_NET_BRIDGE_IO_OK;
}

#ifdef __cplusplus
}
#endif
