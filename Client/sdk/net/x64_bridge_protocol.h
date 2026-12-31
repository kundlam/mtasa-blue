/*
 * MTA x86 network helper <-> x64 Core wire protocol.
 *
 * This header deliberately contains only fixed-width C types. Never add
 * pointers, handles, C++ classes, STL types or platform-sized integers here.
 */
#pragma once

#include <stdint.h>
#include <string.h>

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
    MTA_NET_BRIDGE_ERROR = 21,
    MTA_NET_BRIDGE_SET_FAKE_LAG = 22,
    MTA_NET_BRIDGE_GET_NETWORK_STATE = 23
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
            message_type <= MTA_NET_BRIDGE_GET_NETWORK_STATE);
}

/* Returns nonzero only for a structurally valid header. */
static inline int MtaNetBridgeValidateHeader(const MtaNetBridgeFrameHeader* header)
{
    if (header == 0)
        return 0;

    if (header->magic != MTA_NET_BRIDGE_MAGIC ||
        header->protocol_version != MTA_NET_BRIDGE_PROTOCOL_VERSION ||
        header->flags != 0 ||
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

/*
 * SET_FAKE_LAG payload: packet loss, minimum extra ping, extra-ping
 * variance (u16 each), followed by signed KB/s limit encoded as u32 LE.
 */
#define MTA_NET_BRIDGE_FAKE_LAG_PAYLOAD_SIZE UINT32_C(10)

typedef struct MtaNetBridgeFakeLag
{
    uint16_t packet_loss;
    uint16_t min_extra_ping;
    uint16_t extra_ping_variance;
    int32_t kbps_limit;
} MtaNetBridgeFakeLag;

static inline int MtaNetBridgeEncodeFakeLag(
    uint8_t* output,
    uint32_t output_capacity,
    const MtaNetBridgeFakeLag* settings)
{
    if (output == 0 || settings == 0 ||
        output_capacity < MTA_NET_BRIDGE_FAKE_LAG_PAYLOAD_SIZE ||
        settings->kbps_limit < 0)
        return 0;
    MtaNetBridgeWriteU16LE(output, settings->packet_loss);
    MtaNetBridgeWriteU16LE(output + 2, settings->min_extra_ping);
    MtaNetBridgeWriteU16LE(output + 4, settings->extra_ping_variance);
    MtaNetBridgeWriteU32LE(output + 6, (uint32_t)settings->kbps_limit);
    return 1;
}

static inline int MtaNetBridgeDecodeFakeLag(
    MtaNetBridgeFakeLag* settings,
    const uint8_t* payload,
    uint32_t payload_size)
{
    MtaNetBridgeFakeLag value;
    uint32_t kbps;
    if (settings == 0 || payload == 0 ||
        payload_size != MTA_NET_BRIDGE_FAKE_LAG_PAYLOAD_SIZE)
        return 0;
    value.packet_loss = MtaNetBridgeReadU16LE(payload);
    value.min_extra_ping = MtaNetBridgeReadU16LE(payload + 2);
    value.extra_ping_variance = MtaNetBridgeReadU16LE(payload + 4);
    kbps = MtaNetBridgeReadU32LE(payload + 6);
    if (kbps > INT32_MAX)
        return 0;
    value.kbps_limit = (int32_t)kbps;
    *settings = value;
    return 1;
}

/*
 * START_NETWORK payload: u16 host byte length, printable ASCII host bytes,
 * u16 nonzero port, then one packet-tag flag byte.
 */
#define MTA_NET_BRIDGE_MAX_HOST_BYTES UINT16_C(255)
#define MTA_NET_BRIDGE_START_FIXED_SIZE UINT32_C(5)

typedef struct MtaNetBridgeStartNetwork
{
    char host[MTA_NET_BRIDGE_MAX_HOST_BYTES + 1u];
    uint16_t host_length;
    uint16_t port;
    uint8_t packet_tag;
} MtaNetBridgeStartNetwork;

static inline int MtaNetBridgeEncodeStartNetwork(
    uint8_t* output,
    uint32_t output_capacity,
    const char* host,
    uint16_t port,
    uint8_t packet_tag,
    uint32_t* output_size)
{
    uint32_t i;
    uint32_t host_length = 0;
    if (output == 0 || host == 0 || output_size == 0 ||
        port == 0 || packet_tag > 1)
        return 0;
    while (host[host_length] != '\0' &&
           host_length <= MTA_NET_BRIDGE_MAX_HOST_BYTES)
        ++host_length;
    if (host_length == 0 || host_length > MTA_NET_BRIDGE_MAX_HOST_BYTES ||
        output_capacity < MTA_NET_BRIDGE_START_FIXED_SIZE + host_length)
        return 0;
    for (i = 0; i < host_length; ++i)
    {
        uint8_t ch = (uint8_t)host[i];
        if (ch < 0x21u || ch > 0x7eu)
            return 0;
    }
    MtaNetBridgeWriteU16LE(output, (uint16_t)host_length);
    memcpy(output + 2, host, host_length);
    MtaNetBridgeWriteU16LE(output + 2 + host_length, port);
    output[4 + host_length] = packet_tag;
    *output_size = MTA_NET_BRIDGE_START_FIXED_SIZE + host_length;
    return 1;
}

static inline int MtaNetBridgeDecodeStartNetwork(
    MtaNetBridgeStartNetwork* decoded,
    const uint8_t* payload,
    uint32_t payload_size)
{
    MtaNetBridgeStartNetwork value;
    uint16_t host_length;
    uint32_t i;
    if (decoded == 0 || payload == 0 ||
        payload_size < MTA_NET_BRIDGE_START_FIXED_SIZE)
        return 0;
    host_length = MtaNetBridgeReadU16LE(payload);
    if (host_length == 0 || host_length > MTA_NET_BRIDGE_MAX_HOST_BYTES ||
        payload_size != MTA_NET_BRIDGE_START_FIXED_SIZE + host_length)
        return 0;
    for (i = 0; i < host_length; ++i)
        if (payload[2 + i] < 0x21u || payload[2 + i] > 0x7eu)
            return 0;
    value.host_length = host_length;
    memcpy(value.host, payload + 2, host_length);
    value.host[host_length] = '\0';
    value.port = MtaNetBridgeReadU16LE(payload + 2 + host_length);
    value.packet_tag = payload[4 + host_length];
    if (value.port == 0 || value.packet_tag > 1)
        return 0;
    *decoded = value;
    return 1;
}

/*
 * Canonical SEND_PACKET metadata prefix. Packet bytes follow this 8-byte
 * prefix. Values mirror the source NetPacketPriority, NetPacketReliability
 * and ePacketOrdering enums without exposing compiler enum layouts.
 */
#define MTA_NET_BRIDGE_PACKET_METADATA_SIZE UINT32_C(10)
#define MTA_NET_BRIDGE_PACKET_PRIORITY_COUNT UINT8_C(3)
#define MTA_NET_BRIDGE_PACKET_RELIABILITY_COUNT UINT8_C(5)
#define MTA_NET_BRIDGE_PACKET_ORDERING_COUNT UINT8_C(4)
#define MTA_NET_BRIDGE_INVALID_PACKET_ID UINT8_C(255)

typedef struct MtaNetBridgePacketMetadata
{
    uint8_t packet_id;
    uint8_t priority;
    uint8_t reliability;
    uint8_t ordering;
    uint32_t bit_count;
    uint16_t bitstream_version;
} MtaNetBridgePacketMetadata;

static inline int MtaNetBridgeEncodePacketMetadata(
    uint8_t* output,
    uint32_t output_capacity,
    const MtaNetBridgePacketMetadata* metadata)
{
    if (output == 0 || metadata == 0 ||
        output_capacity < MTA_NET_BRIDGE_PACKET_METADATA_SIZE ||
        metadata->packet_id == MTA_NET_BRIDGE_INVALID_PACKET_ID ||
        metadata->priority >= MTA_NET_BRIDGE_PACKET_PRIORITY_COUNT ||
        metadata->reliability >= MTA_NET_BRIDGE_PACKET_RELIABILITY_COUNT ||
        metadata->ordering >= MTA_NET_BRIDGE_PACKET_ORDERING_COUNT ||
        metadata->bitstream_version == 0 ||
        metadata->bit_count >
            (MTA_NET_BRIDGE_MAX_PAYLOAD - MTA_NET_BRIDGE_PACKET_METADATA_SIZE) * 8u)
        return 0;

    output[0] = metadata->packet_id;
    output[1] = metadata->priority;
    output[2] = metadata->reliability;
    output[3] = metadata->ordering;
    MtaNetBridgeWriteU32LE(output + 4, metadata->bit_count);
    MtaNetBridgeWriteU16LE(output + 8, metadata->bitstream_version);
    return 1;
}

static inline int MtaNetBridgeDecodePacketMetadata(
    MtaNetBridgePacketMetadata* metadata,
    const uint8_t* payload,
    uint32_t payload_size)
{
    MtaNetBridgePacketMetadata decoded;
    uint32_t data_bytes;
    uint32_t used_bits_in_last_byte;

    if (metadata == 0 || payload == 0 ||
        payload_size < MTA_NET_BRIDGE_PACKET_METADATA_SIZE)
        return 0;

    decoded.packet_id = payload[0];
    decoded.priority = payload[1];
    decoded.reliability = payload[2];
    decoded.ordering = payload[3];
    decoded.bit_count = MtaNetBridgeReadU32LE(payload + 4);
    decoded.bitstream_version = MtaNetBridgeReadU16LE(payload + 8);
    if (decoded.packet_id == MTA_NET_BRIDGE_INVALID_PACKET_ID ||
        decoded.priority >= MTA_NET_BRIDGE_PACKET_PRIORITY_COUNT ||
        decoded.reliability >= MTA_NET_BRIDGE_PACKET_RELIABILITY_COUNT ||
        decoded.ordering >= MTA_NET_BRIDGE_PACKET_ORDERING_COUNT ||
        decoded.bitstream_version == 0 ||
        decoded.bit_count >
            (MTA_NET_BRIDGE_MAX_PAYLOAD - MTA_NET_BRIDGE_PACKET_METADATA_SIZE) * 8u)
        return 0;

    data_bytes = (decoded.bit_count + 7u) / 8u;
    if (payload_size != MTA_NET_BRIDGE_PACKET_METADATA_SIZE + data_bytes)
        return 0;

    used_bits_in_last_byte = decoded.bit_count & 7u;
    if (data_bytes != 0 && used_bits_in_last_byte != 0)
    {
        uint8_t unused_mask = (uint8_t)~((1u << used_bits_in_last_byte) - 1u);
        if ((payload[payload_size - 1] & unused_mask) != 0)
            return 0;
    }

    *metadata = decoded;
    return 1;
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

/*
 * Synchronous exact-I/O helpers. The callback is a local transport adapter
 * (for example ReadFile/WriteFile on a named pipe); it is never serialized.
 * A callback returns the number of bytes transferred, or zero on failure.
 */
typedef uint32_t (*MtaNetBridgeIoCallback)(
    void* context, uint8_t* buffer, uint32_t requested);

typedef enum MtaNetBridgeIoResult
{
    MTA_NET_BRIDGE_IO_OK = 0,
    MTA_NET_BRIDGE_IO_INVALID_ARGUMENT = 1,
    MTA_NET_BRIDGE_IO_TRANSPORT_ERROR = 2,
    MTA_NET_BRIDGE_IO_INVALID_HEADER = 3,
    MTA_NET_BRIDGE_IO_BUFFER_TOO_SMALL = 4
} MtaNetBridgeIoResult;

static inline MtaNetBridgeIoResult MtaNetBridgeReadExact(
    MtaNetBridgeIoCallback read_callback,
    void* context,
    uint8_t* buffer,
    uint32_t size)
{
    uint32_t offset = 0;
    if (read_callback == 0 || (buffer == 0 && size != 0))
        return MTA_NET_BRIDGE_IO_INVALID_ARGUMENT;

    while (offset < size)
    {
        uint32_t transferred = read_callback(context, buffer + offset, size - offset);
        if (transferred == 0 || transferred > size - offset)
            return MTA_NET_BRIDGE_IO_TRANSPORT_ERROR;
        offset += transferred;
    }
    return MTA_NET_BRIDGE_IO_OK;
}

static inline MtaNetBridgeIoResult MtaNetBridgeWriteExact(
    MtaNetBridgeIoCallback write_callback,
    void* context,
    const uint8_t* buffer,
    uint32_t size)
{
    uint32_t offset = 0;
    if (write_callback == 0 || (buffer == 0 && size != 0))
        return MTA_NET_BRIDGE_IO_INVALID_ARGUMENT;

    while (offset < size)
    {
        /* The callback's buffer is mutable only for signature compatibility. */
        uint32_t transferred = write_callback(
            context, (uint8_t*)(buffer + offset), size - offset);
        if (transferred == 0 || transferred > size - offset)
            return MTA_NET_BRIDGE_IO_TRANSPORT_ERROR;
        offset += transferred;
    }
    return MTA_NET_BRIDGE_IO_OK;
}

static inline MtaNetBridgeIoResult MtaNetBridgeReadFrame(
    MtaNetBridgeIoCallback read_callback,
    void* context,
    MtaNetBridgeFrameHeader* header,
    uint8_t* payload,
    uint32_t payload_capacity)
{
    uint8_t wire_header[MTA_NET_BRIDGE_WIRE_HEADER_SIZE];
    MtaNetBridgeFrameHeader decoded;
    MtaNetBridgeIoResult result;

    if (header == 0 || read_callback == 0)
        return MTA_NET_BRIDGE_IO_INVALID_ARGUMENT;

    result = MtaNetBridgeReadExact(
        read_callback, context, wire_header, MTA_NET_BRIDGE_WIRE_HEADER_SIZE);
    if (result != MTA_NET_BRIDGE_IO_OK)
        return result;
    if (!MtaNetBridgeDecodeHeader(
            &decoded, wire_header, MTA_NET_BRIDGE_WIRE_HEADER_SIZE))
        return MTA_NET_BRIDGE_IO_INVALID_HEADER;
    if (decoded.payload_size > payload_capacity ||
        (decoded.payload_size != 0 && payload == 0))
        return MTA_NET_BRIDGE_IO_BUFFER_TOO_SMALL;

    if (decoded.payload_size != 0)
    {
        result = MtaNetBridgeReadExact(
            read_callback, context, payload, decoded.payload_size);
        if (result != MTA_NET_BRIDGE_IO_OK)
            return result;
    }

    *header = decoded;
    return MTA_NET_BRIDGE_IO_OK;
}

static inline MtaNetBridgeIoResult MtaNetBridgeWriteFrame(
    MtaNetBridgeIoCallback write_callback,
    void* context,
    const MtaNetBridgeFrameHeader* header,
    const uint8_t* payload,
    uint32_t payload_size)
{
    uint8_t wire_header[MTA_NET_BRIDGE_WIRE_HEADER_SIZE];
    MtaNetBridgeIoResult result;

    if (write_callback == 0 || header == 0 ||
        payload_size != header->payload_size ||
        (payload == 0 && payload_size != 0))
        return MTA_NET_BRIDGE_IO_INVALID_ARGUMENT;
    if (!MtaNetBridgeEncodeHeader(
            wire_header, MTA_NET_BRIDGE_WIRE_HEADER_SIZE, header))
        return MTA_NET_BRIDGE_IO_INVALID_HEADER;

    result = MtaNetBridgeWriteExact(
        write_callback, context, wire_header, MTA_NET_BRIDGE_WIRE_HEADER_SIZE);
    if (result != MTA_NET_BRIDGE_IO_OK)
        return result;
    if (payload_size != 0)
        return MtaNetBridgeWriteExact(
            write_callback, context, (uint8_t*)payload, payload_size);
    return MTA_NET_BRIDGE_IO_OK;
}

#ifdef __cplusplus
}
#endif

#if defined(__cplusplus)
static_assert(sizeof(MtaNetBridgeFrameHeader) == 24, "MTA network bridge header must remain 24 bytes");
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(MtaNetBridgeFrameHeader) == 24, "MTA network bridge header must remain 24 bytes");
#endif
