# x64 client network-module bridge

## Current constraint

The client Core loads `netc.dll` dynamically through `InitNetInterface` and
expects the `CNet` C++ virtual interface from `Client/sdk/net/CNet.h`.
The normal `install_data` action downloads the client module as
`Bin/MTA/netc.dll`; it does not select an x64 client build. The separate
`net_64.dll` download is a server network module and is not ABI-compatible
with the client module.

The x64 Loader checks the PE machine type of both `core.dll` and
`netc.dll`. It deliberately refuses to load the x86 client network module
into the x64 host. Do not remove that check or rename the server module to
pretend it is an x64 client implementation.

## Required ABI surface

The x64 Core expects the existing `CNet` interface and its dependent
`NetBitStreamInterface`, `CBinaryFileInterface` and
`CNetHTTPDownloadManagerInterface` surfaces. C++ objects, vtable pointers,
callbacks, `SString`, STL containers, sockets and memory addresses must
remain local to their owning process. Only explicit, versioned, bounded
wire values may cross IPC.

The full method-group map, bitstream ownership model and implementation gates
are documented in [the CNet adapter contract](x64-cnet-adapter-contract.md).

## Protocol v1

The portable wire definition is `Client/sdk/net/x64_bridge_protocol.h`,
with tests in `Tests/game_sa_modern_abi/network_bridge_protocol_tests.c`.

Every frame starts with a fixed 24-byte little-endian header:

| Field | Width | Meaning |
| --- | ---: | --- |
| magic | 32 bits | `MTNB` signature |
| protocol_version | 16 bits | Must equal 1 |
| message_type | 16 bits | Explicit message enum |
| payload_size | 32 bits | Payload byte count, capped at 1 MiB |
| flags | 32 bits | Reserved |
| sequence | 64 bits | Nonzero monotonically increasing request/event sequence |

The header codec serializes fields explicitly and rejects invalid magic,
versions, message types, nonzero reserved flags, sequence zero and oversized
payloads. Exact-I/O
helpers handle short reads/writes and validate the complete frame before
publishing the decoded header.

### Control and packet payloads

The GET_NETWORK_STATE request has an empty payload and returns two validated
boolean bytes: helper readiness and fake network connected state. The process
integration test checks both values before start, after start and after stop.

The SET_FAKE_LAG request carries three unsigned 16-bit timing/loss values
and a signed 32-bit KB/s limit (preserved bit-for-bit, including sentinel values). The helper validates the exact
10-byte payload before acknowledging it. This currently validates IPC
serialization only; the fake backend does not simulate packet loss or delay.

The canonical SEND_PACKET payload starts with a 10-byte metadata prefix:
packet ID, priority, reliability, ordering channel, bit count and bitstream
version, followed by exactly `ceil(bit_count / 8)` data bytes. The codec validates enum ranges,
exact payload size and canonical unused padding bits. No native enum or
struct memory layout is transmitted.

## Windows helper process

The x86 helper is built separately from
`Client/net_bridge_helper/CMakeLists.txt` using the Win32 platform. The x64
launcher in `Client/sdk/net/x64_bridge_process_win32.h` verifies that the
helper executable is an x86 PE image before starting it.

The endpoints implement:
- local byte-mode named-pipe transport with bounded connection and frame
  receive waits;
- nonce-based HELLO/HELLO_REPLY session negotiation;
- session-token PING/PONG heartbeat and monotonically increasing sequences;
- graceful shutdown and forced process reaping on timeout;
- explicit STOPPED, STARTING, CONNECTED, DEGRADED, STOPPING and FAILED states;
- bounded helper restart with a fresh handshake and session token.

The helper does not load `netc.dll`. It is still a deliberately isolated fake
backend.

## Fake backend integration coverage

The Windows-only x64 integration test launches the separately built x86
helper and exercises the real two-process named-pipe boundary. It currently
covers:
1. handshake and repeated PING/PONG;
2. ready/connected state queries before start, after start, after stop and
   after helper restart (including reset of the fake network state);
3. fake-lag payload validation and acknowledgement;
4. endpoint payload validation for START_NETWORK;
5. a binary packet round trip with packet ID, delivery settings, bit count
   and bitstream version;
6. local rejection of invalid packet IDs, enum values and packet buffers;
7. deliberate helper termination, bounded restart, fresh handshake and a
   post-restart heartbeat;
8. graceful shutdown of the replacement helper.

This is source-level test coverage, not proof of a successful Windows runtime
execution. A successful Actions run is still required before describing the
two-process path as runtime-verified.

## Architecture and remaining work

1. Keep the MTA Core, modern game module, renderer and gameplay callbacks in
   the x64 host.
2. Run the official x86 client network implementation in a dedicated x86
   helper process.
3. Build an x64 compatibility module that implements the existing CNet ABI
   locally and forwards serialized operations to the helper.
4. Keep CNet callbacks on the x64 Core thread. An IPC worker may validate and
   queue messages but must not invoke Core callbacks directly.
5. Use local x64 bitstream objects. Snapshot bytes, used-bit count and version
   at SendPacket time; reconstruct received bitstreams locally before calling
   registered packet handlers.
6. Move high-rate packet data to bounded shared-memory queues and events after
   the control protocol is proven; avoid synchronous pipe round trips for each
   packet.
7. Implement connection state, packet receive, statistics, HTTP, binary-file
   and crash-reporting paths before enabling multiplayer startup.
8. Measure throughput, latency, CPU usage and queue pressure against a native
   x86 client baseline.

The fixed server endpoint and the working Vulkan renderer are independent of
this bridge. No server browser is introduced by this work.

## Current status

The x86 helper launcher, control protocol, heartbeat, bounded recovery and
fake packet path have been added to the development branch. The fake backend
is not a real network implementation and does not load or emulate the official
`netc.dll`. The bridge is not yet wired into Core startup, no real CNet
compatibility module exists yet, and no successful Windows Actions runtime
result has been confirmed. The x64 client must not be described as multiplayer
playable at this stage.
