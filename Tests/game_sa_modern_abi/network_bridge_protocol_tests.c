#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include "../../Client/sdk/net/x64_bridge_protocol.h"

int main(void)
{
    MtaNetBridgeFrameHeader header = {
        MTA_NET_BRIDGE_MAGIC,
        MTA_NET_BRIDGE_PROTOCOL_VERSION,
        MTA_NET_BRIDGE_HELLO,
        0,
        0,
        1
    };

    assert(sizeof(MtaNetBridgeFrameHeader) == 24);
    assert(MtaNetBridgeValidateHeader(&header));

    header.message_type = MTA_NET_BRIDGE_SEND_PACKET;
    header.payload_size = MTA_NET_BRIDGE_MAX_PAYLOAD;
    assert(MtaNetBridgeValidateHeader(&header));

    header.payload_size = MTA_NET_BRIDGE_MAX_PAYLOAD + 1;
    assert(!MtaNetBridgeValidateHeader(&header));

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
    return 0;
}
