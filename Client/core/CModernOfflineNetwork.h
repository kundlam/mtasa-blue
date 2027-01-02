/*
 * Offline network facade for the x64 modern-host bootstrap.
 *
 * The legacy netc module is an x86 binary and cannot be loaded by the x64
 * process. This facade deliberately keeps the Core ABI alive for frontend
 * startup only. It does not provide multiplayer or HTTP networking.
 */
#pragma once

#include <algorithm>
#include <cstring>
#include <cstdarg>
#include "net/CNet.h"

class CModernOfflineHttpDownloadManager final : public CNetHTTPDownloadManagerInterface
{
public:
    uint GetDownloadSizeNow() override { return 0; }
    void ResetDownloadSize() override {}
    const char* GetError() override { return "HTTP networking is unavailable in the x64 offline frontend"; }
    bool ProcessQueuedFiles() override { return true; }
    bool QueueFile(const char*, const char*, void* = nullptr, PFN_DOWNLOAD_FINISHED_CALLBACK = nullptr,
                   const SHttpRequestOptionsTx& = SHttpRequestOptionsTx()) override
    {
        return false;
    }
    void SetMaxConnections(int) override {}
    void Reset() override {}
    bool CancelDownload(void*, PFN_DOWNLOAD_FINISHED_CALLBACK) override { return false; }
    bool GetDownloadStatus(void*, PFN_DOWNLOAD_FINISHED_CALLBACK, SDownloadStatus& status) override
    {
        status = {};
        return false;
    }
};

class CModernOfflineNetwork final : public CNet
{
public:
    bool StartNetwork(const char*, unsigned short, bool = false) override { return false; }
    void StopNetwork() override {}
    void SetFakeLag(unsigned short, unsigned short, unsigned short, int) override {}
    bool IsReady() override { return true; }
    bool IsConnected() override { return false; }
    void DoPulse() override {}
    void Shutdown() override {}
    void RegisterPacketHandler(PPACKETHANDLER) override {}
    NetBitStreamInterface* AllocateNetBitStream() override { return nullptr; }
    void DeallocateNetBitStream(NetBitStreamInterface*) override {}
    bool SendPacket(unsigned char, NetBitStreamInterface*, NetPacketPriority, NetPacketReliability,
                    ePacketOrdering = PACKET_ORDERING_DEFAULT) override { return false; }
    void SetClientPort(unsigned short) override {}
    const char* GetConnectedServer(bool = false) override { return ""; }
    bool GetNetworkStatistics(NetStatistics* out) override
    {
        if (out)
            std::memset(out, 0, sizeof(*out));
        return false;
    }
    const SPacketStat* GetPacketStats() override
    {
        static const SPacketStat emptyStats[256]{};
        return emptyStats;
    }
    int GetPing() override { return 0; }
    unsigned long GetTime() override { return ::GetTickCount(); }
    const char* GetLocalIP() override { return "127.0.0.1"; }
    void GetSerial(char* out, size_t length) override
    {
        if (out && length)
            out[0] = '\0';
    }
    unsigned char GetConnectionError() override { return 0; }
    void SetConnectionError(unsigned char) override {}
    void Reset() override {}
    CNetHTTPDownloadManagerInterface* GetHTTPDownloadManager(EDownloadModeType) override
    {
        static CModernOfflineHttpDownloadManager manager;
        return &manager;
    }
    void SetServerBitStreamVersion(unsigned short) override {}
    unsigned short GetServerBitStreamVersion() override { return 0; }
    void GetStatus(char* out, size_t length) override
    {
        if (out && length)
        {
            constexpr char status[] = "Offline x64 frontend";
            const size_t count = (std::min)(length - 1, sizeof(status) - 1);
            std::memcpy(out, status, count);
            out[count] = '\0';
        }
    }
    unsigned short GetNetRev() override { return 0; }
    unsigned short GetNetRel() override { return 0; }
    const char* GetNextBuffer() override { return nullptr; }
    const char* GetDiagnosticStatus() override { return "Legacy x86 network module unavailable"; }
    void UpdatePingStatus(const char*, size_t, ushort& dataRef, bool& verified) override
    {
        dataRef = 0;
        verified = false;
    }
    bool VerifySignature(const char*, unsigned long) override { return false; }
    void ResetStub(DWORD, ...) override {}
    void ResetStub(DWORD, va_list) override {}
    const char* GetCurrentServerId(bool) override { return ""; }
    bool CheckFile(const char*, const char*, const void* = nullptr, size_t = 0) override { return false; }
    uint GetExtendedErrorCode() override { return 0; }
    void SetTimeoutTime(uint) override {}
    bool ValidateBinaryFileName(const char*) override { return false; }
    CBinaryFileInterface* AllocateBinaryFile() override { return nullptr; }
    bool EncryptDumpfile(const char*, const char*) override { return false; }
    bool DeobfuscateScript(const char*, uint, const char** out, uint* outSize, const char*) override
    {
        if (out)
            *out = nullptr;
        if (outSize)
            *outSize = 0;
        return false;
    }
    void PostCrash() override {}
    int SendTo(SOCKET, const char*, int, int, const struct sockaddr*, int) override { return SOCKET_ERROR; }
};
