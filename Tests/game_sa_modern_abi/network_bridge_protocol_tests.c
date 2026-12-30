#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../../Client/sdk/net/x64_bridge_protocol.h"

int main(void)
{
    MtaNetBridgeFrameHeader header = {
        MTA_NET_BRIDGE_MAGIC,
        MTA_NET_BRIDGE_PROTOCOL_VERSION,
        MTA_NET_BRIDGE_HELLO,
        0,
        0,
        UINT64_C(0x0102030405060708)
    };
    MtaNetBridgeFrameHeader decoded;
    uint8_t wire[MTA_NET_BRIDGE_WIRE_HEADER_SIZE];

    assert(sizeof(MtaNetBridgeFrameHeader) == 24);
    assert(MtaNetBridgeValidateHeader(&header));
    assert(MtaNetBridgeEncodeHeader(wire, sizeof(wire), &header));
    assert(wire[0] == 0x42 && wire[1] == 0x4e &&
           wire[2] == 0x54 && wire[3] == 0x4d);
    assert(wire[16] == 0x08 && wire[17] == 0x07 &&
           wire[18] == 0x06 && wire[19] == 0x05 &&
           wire[20] == 0x04 && wire[21] == 0x03 &&
           wire[22] == 0x02 && wire[23] == 0x01);
    assert(MtaNetBridgeDecodeHeader(&decoded, wire, sizeof(wire)));
    assert(decoded.magic == header.magic);
    assert(decoded.protocol_version == header.protocol_version);
    assert(decoded.message_type == header.message_type);
    assert(decoded.payload_size == header.payload_size);
    assert(decoded.flags == header.flags);
    assert(decoded.sequence == header.sequence);
    assert(!MtaNetBridgeEncodeHeader(wire, 23, &header));
    assert(!MtaNetBridgeDecodeHeader(&decoded, wire, 23));
    assert(!MtaNetBridgeEncodeHeader(NULL, sizeof(wire), &header));
    assert(!MtaNetBridgeDecodeHeader(NULL, wire, sizeof(wire)));

    header.message_type = MTA_NET_BRIDGE_SEND_PACKET;
    header.payload_size = MTA_NET_BRIDGE_MAX_PAYLOAD;
    assert(MtaNetBridgeValidateHeader(&header));
    header.payload_size = MTA_NET_BRIDGE_MAX_PAYLOAD + 1;
    assert(!MtaNetBridgeValidateHeader(&header));
    assert(!MtaNetBridgeEncodeHeader(wire, sizeof(wire), &header));

    header.payload_size = 0;
    header.protocol_version++;
    assert(!MtaNetBridgeValidateHeader(&header));
    header.protocol_version = MTA_NET_BRIDGE_PROTOCOL_VERSION;
    header.message_type = 0;
    assert(!MtaNetBridgeValidateHeader(&header));
    header.message_type = MTA_NET_BRIDGE_ERROR + 1;
    assert(!MtaNetBridgeValidateHeader(&header));
    header.message_type = MTA_NET_BRIDGE_PING;
    header.sequence = 0;
    assert(!MtaNetBridgeValidateHeader(&header));
    assert(!MtaNetBridgeValidateHeader(NULL));

    /* Decode rejects malformed wire data without publishing a partial header. */
    memset(wire, 0, sizeof(wire));
    decoded.sequence = 99;
    assert(!MtaNetBridgeDecodeHeader(&decoded, wire, sizeof(wire)));
    assert(decoded.sequence == 99);
    return 0;
}
