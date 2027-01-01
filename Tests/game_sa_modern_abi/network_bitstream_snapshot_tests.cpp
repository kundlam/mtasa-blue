#include "../../Client/sdk/net/x64_bitstream_snapshot.h"

#include <cassert>
#include <cstring>
#include <cstdint>
#include <vector>

struct FakeBitStream
{
    const std::uint8_t* data;
    int bits;
    unsigned short version;
    int GetNumberOfBitsUsed() const { return bits; }
    unsigned short Version() const { return version; }
    unsigned char* GetData() const { return const_cast<unsigned char*>(data); }
};

int main()
{
    MtaNetBridgeBitStreamSnapshot snapshot;

    const std::uint8_t source[] = {0xA5, 0xFF, 0x7E};
    assert(snapshot.CaptureRaw(source, 10, 0x31));
    assert(snapshot.IsValid());
    assert(snapshot.bit_count == 10);
    assert(snapshot.bitstream_version == 0x31);
    assert(snapshot.bytes.size() == 2);
    assert(snapshot.bytes[0] == 0xA5);
    assert(snapshot.bytes[1] == 0x03); // unused bits were cleared in the copy
    assert(source[1] == 0xFF);         // source storage was not modified

    // Failed capture is transactional: the previous valid snapshot survives.
    assert(!snapshot.CaptureRaw(nullptr, 8, 0x31));
    assert(snapshot.IsValid());
    assert(snapshot.bit_count == 10);

    assert(!snapshot.CaptureRaw(source, 8, 0));
    assert(snapshot.IsValid());

    assert(snapshot.CaptureRaw(nullptr, 0, 0x31));
    assert(snapshot.IsValid());
    assert(snapshot.bytes.empty());
    assert(snapshot.bit_count == 0);

    assert(!snapshot.CaptureRaw(source, (MtaNetBridgeBitStreamSnapshot::kMaxDataBytes + 1u) * 8u, 0x31));
    assert(snapshot.IsValid());

    const std::uint8_t fake_data[] = {0x5A, 0xFE};
    FakeBitStream fake{fake_data, 9, 0x32};
    assert(snapshot.Capture(&fake));
    assert(snapshot.IsValid());
    assert(snapshot.bit_count == 9);
    assert(snapshot.bitstream_version == 0x32);
    assert(snapshot.bytes.size() == 2);
    assert(snapshot.bytes[0] == 0x5A);
    assert(snapshot.bytes[1] == 0x00);

    std::uint8_t wire_payload[32]{};
    std::uint32_t wire_size = 0;
    assert(snapshot.EncodePacketPayload(wire_payload, sizeof(wire_payload),
                                        42, 1, 2, 0, &wire_size));
    assert(wire_size == 12);
    MtaNetBridgePacketMetadata decoded{};
    assert(MtaNetBridgeDecodePacketMetadata(&decoded, wire_payload, wire_size));
    assert(decoded.packet_id == 42);
    assert(decoded.priority == 1);
    assert(decoded.reliability == 2);
    assert(decoded.ordering == 0);
    assert(decoded.bit_count == 9);
    assert(decoded.bitstream_version == 0x32);
    assert(wire_payload[10] == 0x5A);
    assert(wire_payload[11] == 0x00);

    // Receive decoding reconstructs an independently owned snapshot and
    // publishes metadata only after the entire wire payload validates.
    MtaNetBridgePacketMetadata received_metadata{};
    MtaNetBridgeBitStreamSnapshot received_snapshot;
    const std::uint8_t prior_data[] = {0xCC};
    assert(received_snapshot.CaptureRaw(prior_data, 8, 0x33));
    assert(MtaNetBridgeBitStreamSnapshot::DecodePacketPayload(
        wire_payload, wire_size, &received_metadata, &received_snapshot));
    assert(received_metadata.packet_id == 42);
    assert(received_metadata.priority == 1);
    assert(received_metadata.reliability == 2);
    assert(received_metadata.ordering == 0);
    assert(received_snapshot.bit_count == 9);
    assert(received_snapshot.bitstream_version == 0x32);
    assert(received_snapshot.bytes.size() == 2);
    assert(received_snapshot.bytes[0] == 0x5A);
    assert(received_snapshot.bytes[1] == 0x00);

    MtaNetBridgePacketMetadata preserved_metadata = received_metadata;
    const std::uint8_t preserved_byte = received_snapshot.bytes[0];
    std::uint8_t malformed_payload[32]{};
    std::memcpy(malformed_payload, wire_payload, wire_size);
    malformed_payload[11] = 0x80; // non-canonical unused padding bit
    assert(!MtaNetBridgeBitStreamSnapshot::DecodePacketPayload(
        malformed_payload, wire_size, &received_metadata, &received_snapshot));
    assert(received_metadata.packet_id == preserved_metadata.packet_id);
    assert(received_metadata.bit_count == preserved_metadata.bit_count);
    assert(received_snapshot.bit_count == 9);
    assert(received_snapshot.bytes[0] == preserved_byte);
    assert(!MtaNetBridgeBitStreamSnapshot::DecodePacketPayload(
        wire_payload, wire_size - 1, &received_metadata, &received_snapshot));
    assert(received_snapshot.bit_count == 9);

    // Every metadata field is validated by the receive decoder. Failed
    // decodes must leave both the last metadata and owned bytes untouched.
    const std::uint8_t invalid_metadata_offsets[] = {0, 1, 2, 3};
    const std::uint8_t invalid_metadata_values[] = {255, 3, 5, 4};
    for (std::size_t i = 0; i < sizeof(invalid_metadata_offsets); ++i)
    {
        std::uint8_t invalid[32]{};
        std::memcpy(invalid, wire_payload, wire_size);
        invalid[invalid_metadata_offsets[i]] = invalid_metadata_values[i];
        assert(!MtaNetBridgeBitStreamSnapshot::DecodePacketPayload(
            invalid, wire_size, &received_metadata, &received_snapshot));
        assert(received_metadata.packet_id == preserved_metadata.packet_id);
        assert(received_metadata.bit_count == preserved_metadata.bit_count);
        assert(received_snapshot.bit_count == 9);
        assert(received_snapshot.bytes.size() == 2);
        assert(received_snapshot.bytes[0] == preserved_byte);
    }

    std::uint8_t zero_version_payload[32]{};
    std::memcpy(zero_version_payload, wire_payload, wire_size);
    zero_version_payload[8] = 0;
    zero_version_payload[9] = 0;
    assert(!MtaNetBridgeBitStreamSnapshot::DecodePacketPayload(
        zero_version_payload, wire_size, &received_metadata, &received_snapshot));
    assert(received_metadata.packet_id == preserved_metadata.packet_id);
    assert(received_snapshot.bit_count == 9);

    // Extra trailing bytes are rejected even when the metadata itself is valid.
    std::uint8_t oversized_payload[32]{};
    std::memcpy(oversized_payload, wire_payload, wire_size);
    oversized_payload[wire_size] = 0x7F;
    assert(!MtaNetBridgeBitStreamSnapshot::DecodePacketPayload(
        oversized_payload, wire_size + 1, &received_metadata, &received_snapshot));
    assert(received_metadata.packet_id == preserved_metadata.packet_id);
    assert(received_snapshot.bit_count == 9);

    assert(!snapshot.EncodePacketPayload(wire_payload, 11, 42, 1, 2, 0, &wire_size));
    assert(!snapshot.EncodePacketPayload(wire_payload, sizeof(wire_payload),
                                         255, 1, 2, 0, &wire_size));

    FakeBitStream invalid{fake_data, -1, 0x32};
    assert(!snapshot.Capture(&invalid));
    assert(snapshot.IsValid());
    assert(snapshot.bit_count == 9);

    snapshot.Clear();
    assert(!snapshot.IsValid());
    assert(snapshot.bytes.empty());
    return 0;
}
