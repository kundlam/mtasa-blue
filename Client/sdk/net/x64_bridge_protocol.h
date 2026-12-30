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

/*
 * Encode/decode the wire header byte-by-byte. Do not write the C struct
 * directly to a pipe: this keeps the wire format independent of host
 * alignment and native endianness.
 */
#define MTA_NET_BRIDGE_WIRE_HEADER_SIZE UINT32_C(24)

static inline void MtaNetBridgeWriteU16LE(uint8_t* out, uint16_t value)
{
    out[0] = (uint8_t)(value);
    out[1] = (uint8_t)(value >> 8);
}

static inline void MtaNetBridgeWriteU32LE(uint8_t* out, uint32_t value)
{
    out[0] = (uint8_t)(value);
    out[1] = (uint8_t)(value >> 8);
    out[2] = (uint8_t)(value >> 16);
    out[3] = (uint8_t)(value >> 24);
}

static inline void MtaNetBridgeWriteU64LE(uint8_t* out, uint64_t value)
{
    MtaNetBridgeWriteU32LE(out, (uint32_t)value);
    MtaNetBridgeWriteU32LE(out + 4, (uint32_t)(value >> 32));
}

static inline uint16_t MtaNetBridgeReadU16LE(const uint8_t* in)
{
    return (uint16_t)((uint16_t)in[0] | ((uint16_t)in[1] << 8));
}

static inline uint32_t MtaNetBridgeReadU32LE(const uint8_t* in)
{
    return (uint32_t)in[0] |
           ((uint32_t)in[1] << 8) |
           ((uint32_t)in[2] << 16) |
           ((uint32_t)in[3] << 24);
}

static inline uint64_t MtaNetBridgeReadU64LE(const uint8_t* in)
{
    return (uint64_t)MtaNetBridgeReadU32LE(in) |
           ((uint64_t)MtaNetBridgeReadU32LE(in + 4) << 32);
}

/* Returns zero for invalid arguments or an invalid header. */
static inline int MtaNetBridgeEncodeHeader(
    uint8_t* output,
    uint32_t output_size,
    const MtaNetBridgeFrameHeader* header)
{
    if (output == 0 || header == 0 ||
        output_size < MTA_NET_BRIDGE_WIRE_HEADER_SIZE ||
        !MtaNetBridgeValidateHeader(header))
        return 0;

    MtaNetBridgeWriteU32LE(output, header->magic);
    MtaNetBridgeWriteU16LE(output + 4, header->protocol_version);
    MtaNetBridgeWriteU16LE(output + 6, header->message_type);
    MtaNetBridgeWriteU32LE(output + 8, header->payload_size);
    MtaNetBridgeWriteU32LE(output + 12, header->flags);
    MtaNetBridgeWriteU64LE(output + 16, header->sequence);
    return 1;
}

/* Returns zero for a short buffer, null output, or invalid decoded header. */
static inline int MtaNetBridgeDecodeHeader(
    MtaNetBridgeFrameHeader* header,
    const uint8_t* input,
    uint32_t input_size)
{
    MtaNetBridgeFrameHeader decoded;

    if (header == 0 || input == 0 ||
        input_size < MTA_NET_BRIDGE_WIRE_HEADER_SIZE)
        return 0;

    decoded.magic = MtaNetBridgeReadU32LE(input);
    decoded.protocol_version = MtaNetBridgeReadU16LE(input + 4);
    decoded.message_type = MtaNetBridgeReadU16LE(input + 6);
    decoded.payload_size = MtaNetBridgeReadU32LE(input + 8);
    decoded.flags = MtaNetBridgeReadU32LE(input + 12);
    decoded.sequence = MtaNetBridgeReadU64LE(input + 16);

    if (!MtaNetBridgeValidateHeader(&decoded))
        return 0;

    *header = decoded;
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
