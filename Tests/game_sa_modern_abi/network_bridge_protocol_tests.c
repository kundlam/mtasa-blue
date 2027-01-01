#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../../Client/sdk/net/x64_bridge_protocol.h"

typedef struct TestStream
{
    uint8_t bytes[128];
    uint32_t size;
    uint32_t position;
    uint32_t max_chunk;
    int fail_after;
    int calls;
} TestStream;

static uint32_t TestRead(void* context, uint8_t* buffer, uint32_t requested)
{
    TestStream* stream = (TestStream*)context;
    uint32_t available = stream->size - stream->position;
    uint32_t count = requested;
    stream->calls++;
    if (stream->fail_after >= 0 && stream->calls > stream->fail_after)
        return 0;
    if (count > available) count = available;
    if (count > stream->max_chunk) count = stream->max_chunk;
    if (count != 0)
    {
        memcpy(buffer, stream->bytes + stream->position, count);
        stream->position += count;
    }
    return count;
}

static uint32_t TestWrite(void* context, uint8_t* buffer, uint32_t requested)
{
    TestStream* stream = (TestStream*)context;
    uint32_t available = (uint32_t)sizeof(stream->bytes) - stream->size;
    uint32_t count = requested;
    stream->calls++;
    if (stream->fail_after >= 0 && stream->calls > stream->fail_after)
        return 0;
    if (count > available) count = available;
    if (count > stream->max_chunk) count = stream->max_chunk;
    if (count != 0)
    {
        memcpy(stream->bytes + stream->size, buffer, count);
        stream->size += count;
    }
    return count;
}

int main(void)
{
    MtaNetBridgeFrameHeader header = {
        MTA_NET_BRIDGE_MAGIC, MTA_NET_BRIDGE_PROTOCOL_VERSION,
        MTA_NET_BRIDGE_SEND_PACKET, 5, 0, UINT64_C(0x0102030405060708)
    };
    MtaNetBridgeFrameHeader decoded;
    uint8_t payload[] = { 9, 8, 7, 6, 5 };
    uint8_t received[8] = { 0 };
    uint8_t wire[MTA_NET_BRIDGE_WIRE_HEADER_SIZE];
    TestStream stream;
    MtaNetBridgePacketMetadata packet_metadata = { 42, 0, 3, 2, 13, 0x30 };
    MtaNetBridgePacketMetadata decoded_metadata;
    uint8_t packet_payload[MTA_NET_BRIDGE_PACKET_METADATA_SIZE + 2] = { 0 };
    uint8_t start_payload[MTA_NET_BRIDGE_START_FIXED_SIZE + 32];
    uint32_t start_payload_size = 0;
    MtaNetBridgeStartNetwork decoded_start;
    MtaNetBridgeFakeLag fake_lag = { 25, 80, 20, 512 };
    MtaNetBridgeFakeLag decoded_fake_lag;
    uint8_t fake_lag_payload[MTA_NET_BRIDGE_FAKE_LAG_PAYLOAD_SIZE];

    assert(sizeof(MtaNetBridgeFrameHeader) == 24);
    assert(MtaNetBridgeEncodeHeader(wire, sizeof(wire), &header));
    assert(wire[0] == 0x42 && wire[1] == 0x4e &&
           wire[2] == 0x54 && wire[3] == 0x4d);
    assert(wire[16] == 0x08 && wire[23] == 0x01);
    assert(MtaNetBridgeDecodeHeader(&decoded, wire, sizeof(wire)));
    assert(decoded.sequence == header.sequence);
    assert(decoded.payload_size == header.payload_size);
    assert(!MtaNetBridgeEncodeHeader(wire, 23, &header));
    assert(!MtaNetBridgeDecodeHeader(&decoded, wire, 23));
    header.flags = 1;
    assert(!MtaNetBridgeEncodeHeader(wire, sizeof(wire), &header));
    header.flags = 0;
    header.message_type = MTA_NET_BRIDGE_SET_FAKE_LAG;
    assert(MtaNetBridgeEncodeHeader(wire, sizeof(wire), &header));
    assert(MtaNetBridgeDecodeHeader(&decoded, wire, sizeof(wire)));
    assert(decoded.message_type == MTA_NET_BRIDGE_SET_FAKE_LAG);
    header.message_type = MTA_NET_BRIDGE_GET_NETWORK_STATE;
    assert(MtaNetBridgeEncodeHeader(wire, sizeof(wire), &header));
    assert(MtaNetBridgeDecodeHeader(&decoded, wire, sizeof(wire)));
    assert(decoded.message_type == MTA_NET_BRIDGE_GET_NETWORK_STATE);
    header.message_type = MTA_NET_BRIDGE_SEND_PACKET;

    memset(&stream, 0, sizeof(stream));
    stream.max_chunk = 3;
    stream.fail_after = -1;
    assert(MtaNetBridgeWriteFrame(TestWrite, &stream, &header,
                                  payload, sizeof(payload)) == MTA_NET_BRIDGE_IO_OK);
    assert(stream.size == MTA_NET_BRIDGE_WIRE_HEADER_SIZE + sizeof(payload));
    stream.position = 0;
    stream.calls = 0;
    assert(MtaNetBridgeReadFrame(TestRead, &stream, &decoded,
                                 received, sizeof(received)) == MTA_NET_BRIDGE_IO_OK);
    assert(decoded.sequence == header.sequence);
    assert(decoded.payload_size == sizeof(payload));
    assert(memcmp(payload, received, sizeof(payload)) == 0);

    stream.position = 0;
    stream.calls = 0;
    assert(MtaNetBridgeReadFrame(TestRead, &stream, &decoded,
                                 received, 4) == MTA_NET_BRIDGE_IO_BUFFER_TOO_SMALL);
    assert(!MtaNetBridgeValidateHeader(NULL));
    assert(MtaNetBridgeWriteFrame(TestWrite, &stream, &header,
                                  payload, 4) == MTA_NET_BRIDGE_IO_INVALID_ARGUMENT);

    assert(MtaNetBridgeEncodeFakeLag(fake_lag_payload,
        sizeof(fake_lag_payload), &fake_lag));
    assert(MtaNetBridgeDecodeFakeLag(&decoded_fake_lag,
        fake_lag_payload, sizeof(fake_lag_payload)));
    assert(decoded_fake_lag.packet_loss == fake_lag.packet_loss);
    assert(decoded_fake_lag.min_extra_ping == fake_lag.min_extra_ping);
    assert(decoded_fake_lag.extra_ping_variance == fake_lag.extra_ping_variance);
    assert(decoded_fake_lag.kbps_limit == fake_lag.kbps_limit);
    fake_lag.kbps_limit = -1;
    assert(MtaNetBridgeEncodeFakeLag(fake_lag_payload,
        sizeof(fake_lag_payload), &fake_lag));
    assert(MtaNetBridgeDecodeFakeLag(&decoded_fake_lag,
        fake_lag_payload, sizeof(fake_lag_payload)));
    assert(decoded_fake_lag.kbps_limit == -1);
    fake_lag.kbps_limit = 512;
    MtaNetBridgeWriteU32LE(fake_lag_payload + 6, UINT32_MAX);
    assert(MtaNetBridgeDecodeFakeLag(&decoded_fake_lag,
        fake_lag_payload, sizeof(fake_lag_payload)));
    assert(decoded_fake_lag.kbps_limit == -1);

    assert(MtaNetBridgeEncodeStartNetwork(start_payload,
        sizeof(start_payload), "127.0.0.1", 22003, 1, &start_payload_size));
    assert(MtaNetBridgeDecodeStartNetwork(&decoded_start,
        start_payload, start_payload_size));
    assert(strcmp(decoded_start.host, "127.0.0.1") == 0);
    assert(decoded_start.port == 22003 && decoded_start.packet_tag == 1);
    memset(&decoded_start, 0x5a, sizeof(decoded_start));
    assert(!MtaNetBridgeEncodeStartNetwork(start_payload,
        sizeof(start_payload), "bad host", 22003, 0, &start_payload_size));
    assert(!MtaNetBridgeEncodeStartNetwork(start_payload,
        sizeof(start_payload), "127.0.0.1", 0, 0, &start_payload_size));
    start_payload[ start_payload_size - 1 ] = 2;
    assert(!MtaNetBridgeDecodeStartNetwork(&decoded_start,
        start_payload, start_payload_size));
    assert((unsigned char)decoded_start.host[0] == 0x5a);
    assert(decoded_start.host_length == 0x5a5a);

    assert(MtaNetBridgeEncodePacketMetadata(packet_payload,
        sizeof(packet_payload), &packet_metadata));
    packet_payload[8] = 0x30;
    packet_payload[9] = 0x00; /* Bitstream version 0x0030. */
    packet_payload[10] = 0x5a;
    packet_payload[11] = 0x07; /* 13 bits: only the low five bits are used. */
    assert(MtaNetBridgeDecodePacketMetadata(&decoded_metadata,
        packet_payload, sizeof(packet_payload)));
    assert(decoded_metadata.packet_id == packet_metadata.packet_id);
    assert(decoded_metadata.priority == packet_metadata.priority);
    assert(decoded_metadata.reliability == packet_metadata.reliability);
    assert(decoded_metadata.ordering == packet_metadata.ordering);
    assert(decoded_metadata.bit_count == packet_metadata.bit_count);
    assert(decoded_metadata.bitstream_version == packet_metadata.bitstream_version);

    /* Invalid receive metadata must not partially overwrite the last result. */
    {
        MtaNetBridgePacketMetadata preserved = decoded_metadata;
        uint8_t invalid_values[4] = { 255, 3, 5, 4 };
        unsigned int i;
        for (i = 0; i < 4; ++i)
        {
            uint8_t saved = packet_payload[i];
            packet_payload[i] = invalid_values[i];
            assert(!MtaNetBridgeDecodePacketMetadata(&decoded_metadata,
                packet_payload, sizeof(packet_payload)));
            assert(decoded_metadata.packet_id == preserved.packet_id);
            assert(decoded_metadata.priority == preserved.priority);
            assert(decoded_metadata.reliability == preserved.reliability);
            assert(decoded_metadata.ordering == preserved.ordering);
            packet_payload[i] = saved;
        }
        packet_payload[8] = 0;
        packet_payload[9] = 0;
        assert(!MtaNetBridgeDecodePacketMetadata(&decoded_metadata,
            packet_payload, sizeof(packet_payload)));
        assert(decoded_metadata.bitstream_version == preserved.bitstream_version);
        packet_payload[8] = 0x30;
        packet_payload[9] = 0x00;
    }

    packet_payload[11] = 0x87; /* Non-canonical unused high bits. */
    assert(!MtaNetBridgeDecodePacketMetadata(&decoded_metadata,
        packet_payload, sizeof(packet_payload)));
    packet_payload[11] = 0x07;
    assert(!MtaNetBridgeDecodePacketMetadata(&decoded_metadata,
        packet_payload, sizeof(packet_payload) - 1));
    packet_metadata.bitstream_version = 0;
    assert(!MtaNetBridgeEncodePacketMetadata(packet_payload,
        sizeof(packet_payload), &packet_metadata));
    packet_metadata.bitstream_version = 0x30;
    packet_metadata.packet_id = MTA_NET_BRIDGE_INVALID_PACKET_ID;
    assert(!MtaNetBridgeEncodePacketMetadata(packet_payload,
        sizeof(packet_payload), &packet_metadata));

    memset(&stream, 0, sizeof(stream));
    stream.max_chunk = 2;
    stream.fail_after = 1;
    assert(MtaNetBridgeReadExact(TestRead, &stream, received, 4) ==
           MTA_NET_BRIDGE_IO_TRANSPORT_ERROR);
    return 0;
}
