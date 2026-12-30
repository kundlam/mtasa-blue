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
#include <stdio.h>
#include <wchar.h>
#include <string.h>

#include "x64_bridge_pipe_win32.h"

#pragma comment(lib, "bcrypt.lib")

typedef struct MtaNetBridgeWin32Helper
{
    MtaNetBridgeWin32Pipe pipe;
    PROCESS_INFORMATION process;
    uint64_t session_nonce;
    int connected;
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
    helper->connected = 0;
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
    uint8_t hello_nonce[8];
    uint8_t reply_payload[16];
    MtaNetBridgeFrameHeader hello;
    MtaNetBridgeFrameHeader reply;
    DWORD wait_result;

    if (helper == 0 || helper_path == 0 || helper_path[0] == L'\0')
        return 0;

    MtaNetBridgeWin32ResetHelper(helper);
    if (BCryptGenRandom(0, hello_nonce, sizeof(hello_nonce),
            BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        return 0;

    _snwprintf_s(pipe_name, _countof(pipe_name), _TRUNCATE,
        L"\\\\.\\pipe\\MtaNetBridge-%lu-%llu",
        GetCurrentProcessId(), (unsigned long long)GetTickCount64());

    if (!MtaNetBridgeWin32CreateServer(
            &helper->pipe, pipe_name, security_attributes))
        return 0;

    _snwprintf_s(command_line, _countof(command_line), _TRUNCATE,
        L"\"%s\" --pipe \"%s\"", helper_path, pipe_name);

    {
        STARTUPINFOW startup;
        ZeroMemory(&startup, sizeof(startup));
        startup.cb = sizeof(startup);
        if (!CreateProcessW(helper_path, command_line, 0, 0, FALSE,
                CREATE_NO_WINDOW, 0, 0, &startup, &helper->process))
        {
            MtaNetBridgeWin32Close(&helper->pipe);
            return 0;
        }
    }

    /* ConnectNamedPipe is released when the helper connects or exits. */
    if (!MtaNetBridgeWin32Accept(&helper->pipe))
        goto fail;

    if (MtaNetBridgeReadFrame(MtaNetBridgeWin32Read, &helper->pipe,
            &hello, reply_payload, sizeof(reply_payload)) != MTA_NET_BRIDGE_IO_OK ||
        hello.message_type != MTA_NET_BRIDGE_HELLO ||
        hello.sequence != 1 ||
        hello.payload_size != sizeof(hello_nonce))
        goto fail;

    if (BCryptGenRandom(0, reply_payload + 8, 8,
            BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        goto fail;

    /* The helper's nonce is echoed to bind the reply to this connection. */
    memcpy(reply_payload, reply_payload, 8);
    if (MtaNetBridgeWriteFrame(MtaNetBridgeWin32Write, &helper->pipe,
            &(MtaNetBridgeFrameHeader){
                MTA_NET_BRIDGE_MAGIC,
                MTA_NET_BRIDGE_PROTOCOL_VERSION,
                MTA_NET_BRIDGE_HELLO_REPLY,
                sizeof(reply_payload),
                0,
                1
            }, reply_payload, sizeof(reply_payload)) != MTA_NET_BRIDGE_IO_OK)
        goto fail;

    helper->session_nonce = MtaNetBridgeReadU64LE(reply_payload + 8);
    helper->connected = 1;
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
    return 0;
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
        shutdown.magic = MTA_NET_BRIDGE_MAGIC;
        shutdown.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
        shutdown.message_type = MTA_NET_BRIDGE_SHUTDOWN;
        shutdown.payload_size = 0;
        shutdown.flags = 0;
        shutdown.sequence = 2;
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
