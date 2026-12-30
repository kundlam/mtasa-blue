/*
 * MTA x86 network helper <-> x64 Core wire protocol.
 *
 * This header deliberately contains only fixed-width C types. Never add
 * pointers, handles, C++ classes, STL types or platform-sized integers here.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MTA_NET_BRIDGE_MAGIC              UINT32_C(0x4D544E42) /* MTNB */
#define MTA_NET_BRIDGE_PROTOCOL_VERSION   UINT16_C(1)
#define MTA_NET_BRIDGE_MAX_PAYLOAD        UINT32_C(1048576)

typedef enum MtaNetBridgeMessageType
{
    MTA_NET_BRIDGE_HELLO = 1,
    MTA_NET_BRIDGE_HELLO_REPLY = 2,
    MTA_NET_BRIDGE_SHUTDOWN = 3,
    MTA_NET_BRIDGE_PING = 4,
    MTA_NET_BRIDGE_PONG = 5,
    MTA_NET_BRIDGE_START_NETWORK = 16,
    MTA_NET_BRIDGE_STOP_NETWORK = 17,
    MTA_NET_BRIDGE_SEND_PACKET = 18,
    MTA_NET_BRIDGE_PACKET_RECEIVED = 19,
    MTA_NET_BRIDGE_RESULT = 20,
    MTA_NET_BRIDGE_ERROR = 21
} MtaNetBridgeMessageType;

/*
 * Serialized immediately before the payload. All integer fields use
 * little-endian byte order, matching Windows x86/x64. The header is exactly
 * 24 bytes on every supported compiler and architecture.
 */
typedef struct MtaNetBridgeFrameHeader
{
    uint32_t magic;
    uint16_t protocol_version;
    uint16_t message_type;
    uint32_t payload_size;
    uint32_t flags;
    uint64_t sequence;
} MtaNetBridgeFrameHeader;

static inline int MtaNetBridgeIsKnownMessageType(uint16_t message_type)
{
    return (message_type >= MTA_NET_BRIDGE_HELLO &&
            message_type <= MTA_NET_BRIDGE_PONG) ||
           (message_type >= MTA_NET_BRIDGE_START_NETWORK &&
            message_type <= MTA_NET_BRIDGE_ERROR);
}

/* Returns nonzero only for a structurally valid header. */
static inline int MtaNetBridgeValidateHeader(const MtaNetBridgeFrameHeader* header)
{
    if (header == 0)
        return 0;

    if (header->magic != MTA_NET_BRIDGE_MAGIC ||
        header->protocol_version != MTA_NET_BRIDGE_PROTOCOL_VERSION ||
        !MtaNetBridgeIsKnownMessageType(header->message_type) ||
        header->payload_size > MTA_NET_BRIDGE_MAX_PAYLOAD ||
        header->sequence == 0)
        return 0;

    return 1;
}

#ifdef __cplusplus
}
#endif

#if defined(__cplusplus)
static_assert(sizeof(MtaNetBridgeFrameHeader) == 24, "MTA network bridge header must remain 24 bytes");
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(MtaNetBridgeFrameHeader) == 24, "MTA network bridge header must remain 24 bytes");
#endif
