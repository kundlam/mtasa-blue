/*
 * Owned, process-independent snapshot of an MTA network bitstream.
 *
 * The CNet ABI and NetBitStreamInterface remain local to the x64 process.
 * Only this bounded byte snapshot and its scalar metadata cross the IPC
 * boundary; no interface pointer or allocator ownership crosses processes.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include <cstring>

#include "x64_bridge_protocol.h"

struct MtaNetBridgeBitStreamSnapshot
{
    static constexpr std::uint32_t kMaxWirePayloadBytes = 1024u * 1024u;
    static constexpr std::uint32_t kMetadataBytes = 10u;
    static constexpr std::uint32_t kMaxDataBytes =
        kMaxWirePayloadBytes - kMetadataBytes;

    std::vector<std::uint8_t> bytes;
    std::uint32_t bit_count = 0;
    std::uint16_t bitstream_version = 0;

    void Clear()
    {
        bytes.clear();
        bit_count = 0;
        bitstream_version = 0;
    }

    bool CaptureRaw(const std::uint8_t* data, std::uint32_t bits,
                    std::uint16_t version)
    {
        if (version == 0 || bits > kMaxDataBytes * 8u)
            return false;

        const std::uint32_t byte_count = (bits + 7u) / 8u;
        if (byte_count != 0 && data == nullptr)
            return false;

        std::vector<std::uint8_t> copy;
        if (byte_count != 0)
            copy.assign(data, data + byte_count);

        // The wire format requires unused high bits in the final byte to be
        // zero. Normalize the copy without modifying the caller's bitstream.
        const std::uint32_t tail_bits = bits & 7u;
        if (byte_count != 0 && tail_bits != 0)
            copy.back() &= static_cast<std::uint8_t>((1u << tail_bits) - 1u);

        bytes.swap(copy);
        bit_count = bits;
        bitstream_version = version;
        return true;
    }

    /*
     * T is intentionally duck-typed so this small SDK utility does not expose
     * or duplicate the large NetBitStreamInterface virtual ABI.
     */
    template <typename TBitStream>
    bool Capture(const TBitStream* stream)
    {
        if (stream == nullptr)
            return false;

        const int signed_bits = stream->GetNumberOfBitsUsed();
        if (signed_bits < 0)
            return false;

        const auto bits = static_cast<std::uint32_t>(signed_bits);
        const auto version = stream->Version();
        const auto* data = stream->GetData();
        return CaptureRaw(data, bits, version);
    }

    bool EncodePacketPayload(std::uint8_t* output, std::uint32_t capacity,
                             std::uint8_t packet_id, std::uint8_t priority,
                             std::uint8_t reliability, std::uint8_t ordering,
                             std::uint32_t* output_size) const
    {
        if (output == nullptr || output_size == nullptr || !IsValid())
            return false;

        const std::uint32_t total_size =
            kMetadataBytes + static_cast<std::uint32_t>(bytes.size());
        if (capacity < total_size)
            return false;

        MtaNetBridgePacketMetadata metadata{};
        metadata.packet_id = packet_id;
        metadata.priority = priority;
        metadata.reliability = reliability;
        metadata.ordering = ordering;
        metadata.bit_count = bit_count;
        metadata.bitstream_version = bitstream_version;
        if (!MtaNetBridgeEncodePacketMetadata(output, capacity, &metadata))
            return false;

        if (!bytes.empty())
            std::memcpy(output + kMetadataBytes, bytes.data(), bytes.size());
        *output_size = total_size;
        return true;
    }

    /*
     * Decode an owned receive payload. Metadata and snapshot are published
     * only after the complete packet has passed wire validation and the data
     * copy has succeeded. Existing output values survive malformed input.
     */
    static bool DecodePacketPayload(const std::uint8_t* payload,
                                    std::uint32_t payload_size,
                                    MtaNetBridgePacketMetadata* metadata_out,
                                    MtaNetBridgeBitStreamSnapshot* snapshot_out)
    {
        if (payload == nullptr || metadata_out == nullptr || snapshot_out == nullptr)
            return false;

        MtaNetBridgePacketMetadata decoded{};
        if (!MtaNetBridgeDecodePacketMetadata(&decoded, payload, payload_size))
            return false;

        MtaNetBridgeBitStreamSnapshot snapshot;
        const std::uint32_t data_bytes = (decoded.bit_count + 7u) / 8u;
        if (!snapshot.CaptureRaw(payload + kMetadataBytes, decoded.bit_count,
                                 decoded.bitstream_version))
            return false;
        if (snapshot.bytes.size() != data_bytes)
            return false;

        *metadata_out = decoded;
        snapshot_out->bytes.swap(snapshot.bytes);
        snapshot_out->bit_count = snapshot.bit_count;
        snapshot_out->bitstream_version = snapshot.bitstream_version;
        return true;
    }

    bool IsValid() const
    {
        if (bitstream_version == 0 || bit_count > kMaxDataBytes * 8u)
            return false;
        if (bytes.size() != (bit_count + 7u) / 8u)
            return false;
        const std::uint32_t tail_bits = bit_count & 7u;
        if (tail_bits != 0 && !bytes.empty())
        {
            const auto unused_mask =
                static_cast<std::uint8_t>(0xffu << tail_bits);
            if ((bytes.back() & unused_mask) != 0)
                return false;
        }
        return true;
    }
};
