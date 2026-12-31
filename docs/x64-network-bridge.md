# x64 client network-module bridge

## Current constraint

The client Core loads `netc.dll` dynamically through `InitNetInterface` and
expects the `CNet` C++ virtual interface from `Client/sdk/net/CNet.h`.
The normal `install_data` action downloads the client module as
`Bin/MTA/netc.dll`; it does not select an x64 client build. The separate
`net_64.dll` download is a server network module and must not be renamed to
`netc.dll` or treated as ABI-compatible with the client module.

The x64 Loader checks the PE machine type of both `core.dll` and `netc.dll`.
It deliberately refuses to load the x86 client network module into the x64
host. The x64 bootstrap artifact therefore contains only components that are
actually built and verified as AMD64; it does not re-label or package the x86
`netc.dll`.

The client network implementation is distributed as a binary dependency, not
as a build target in this repository. A current MTA developer discussion also
reports using an out-of-process COM bridge to communicate with the 32-bit
client DLL, with measurable latency/performance costs:
https://forum.multitheftauto.com/topic/148783-netcdll-x64/

## Required ABI surface

The x64 Core expects the `CNet` interface in `Client/sdk/net/CNet.h`. The
bridge cannot pass C++ objects, vtable pointers, callbacks, `SString`,
`std::map`, or memory addresses across the process boundary. These must be
represented by a versioned, pointer-free wire protocol.

The surface includes:

- Connection lifecycle: `StartNetwork`, `StopNetwork`, `IsReady`,
  `IsConnected`, `DoPulse`, `Shutdown`, `Reset`.
- Packet path: packet-handler registration, bitstream allocation and
  deallocation, packet send, packet receive delivery.
- Connection state: client port, connected host, ping, time, local IP,
  serial, connection error, status, server bitstream version, revision/release.
- Diagnostics and validation: statistics, packet stats, diagnostic status,
  signature verification, file validation, timeout and extended error.
- Binary files and crash reporting: binary-file allocation, dump encryption,
  script deobfuscation, crash notification, socket send.
- HTTP downloads: queue, process, cancel, progress, result data, headers,
  request options and completion callbacks.

The packet path also depends on `NetBitStreamInterface` and the HTTP manager
interface in `Shared/sdk/net/`. The bridge must preserve packet bytes and
ordering semantics exactly; it must not serialize raw pointers or C++ object
layouts.

## Initial wire contract

The first protocol contract is implemented in
`Client/sdk/net/x64_bridge_protocol.h` and tested by
`Tests/game_sa_modern_abi/network_bridge_protocol_tests.c`.

Protocol v1 starts every message with a fixed 24-byte header:

| Field | Width | Meaning |
| --- | ---: | --- |
| magic | 32 bits | `MTNB` signature |
| protocol_version | 16 bits | Must equal 1 |
| message_type | 16 bits | Explicit message enum; unknown values are rejected |
| payload_size | 32 bits | Payload byte count, capped at 1 MiB |
| flags | 32 bits | Reserved for message flags |
| sequence | 64 bits | Nonzero request/event sequence |

All fields are fixed-width little-endian integers. The initial message types
cover handshake, shutdown, ping/pong, network start/stop, packet send/receive,
result and error. The header validator rejects null headers, bad magic,
unsupported versions, unknown message types, oversized payloads and sequence
zero. `MtaNetBridgeEncodeHeader` and `MtaNetBridgeDecodeHeader` serialize each
field explicitly in little-endian order; callers must not write the native C
struct directly to IPC. Decode requires all 24 header bytes and publishes the
result only after validation. The encoder similarly rejects invalid headers
and undersized output buffers. The same header also provides exact-I/O frame
helpers around a local read/write callback. They handle short transfers,
reject zero-progress transport failures, validate the header before accepting
a payload, enforce the caller's payload capacity, and publish the decoded
header only after the complete frame has arrived. The callback is a local
adapter and is never part of the wire format. The Windows named-pipe adapter
and initial x86 helper process are implemented below; shared-memory queues
and CNet method dispatch are still outstanding.

The protocol header also defines a canonical 8-byte SEND_PACKET metadata
prefix: packet ID, priority, reliability, ordering channel and bit count.
Portable encode/decode helpers validate enum ranges, exact payload length and
unused padding bits. These helpers are independent of the current fake echo
operation; the real packet adapter must use them when packet metadata is
introduced into the process boundary.

## Initial Win32 control transport

A byte-mode named-pipe adapter now lives in
`Client/sdk/net/x64_bridge_pipe_win32.h`. It creates a local-only server
endpoint, accepts a connection (including the connect-before-accept race),
opens a client endpoint with a bounded `WaitNamedPipe` wait, and exposes
`ReadFile`/`WriteFile` callbacks for the exact-frame codec. The server
sets `PIPE_REJECT_REMOTE_CLIENTS`. The adapter is synchronous and intended
only for low-frequency control messages, not the high-rate packet path.

This is not yet a secure authenticated channel: the process launcher must
choose a non-spoofable pipe name and apply an appropriate security descriptor
or verify the connecting process identity before trusting the peer. The simple accept helper is blocking; the process launcher uses the bounded
accept variant, which also detects early helper exit. Explicit cancellation
of an in-progress startup remains future work. The portable protocol tests cover short reads/writes,
buffer limits and transport failure paths; the Win32 adapter itself still
needs a Windows compile/smoke test.

## First helper process and handshake implementation

The x86 helper executable is defined in
`Client/net_bridge_helper/CMakeLists.txt` and implemented in
`Client/net_bridge_helper/main.c`. Its CMake project refuses a 64-bit build,
so it must be configured with the Win32 generator/platform. It accepts its
named-pipe endpoint through the `--pipe` argument, generates a fresh nonce
with the Windows system RNG, sends a protocol-v1 HELLO, validates the matching
HELLO_REPLY, and then waits for SHUTDOWN. It does not load `netc.dll` yet.

The x64 host-side process API is in
`Client/sdk/net/x64_bridge_process_win32.h`. It creates a unique local pipe,
checks the helper image's PE machine field for 32-bit x86 before launch,
starts it with `CreateProcessW`, enforces a connection deadline while also
checking for early helper exit, validates the HELLO frame, echoes the helper
nonce in HELLO_REPLY, and stores the second reply nonce as a session token. Stop sends SHUTDOWN and waits for process exit, forcibly terminating
the helper if it does not exit within the requested timeout. The x64 API also
provides `MtaNetBridgeWin32PingHelper`: it sends a session-token PING with a
monotonic sequence and requires a matching PONG before the supplied deadline.
The helper validates the session token and strictly increasing request
sequences, and exits on malformed or unexpected control messages. The timed
receive checks both pipe availability and helper process state rather than
blocking indefinitely in `ReadFile`.

The Windows ABI workflow now builds the helper separately with the Win32
platform and compiles the x64 launcher smoke test. These are build checks,
not yet an end-to-end two-process runtime test. PING/PONG is implemented in
the two endpoints but still needs a Windows runtime integration test. The caller must provide a
restricted pipe security descriptor and a trusted helper path; the current
API does not yet verify the helper executable's signature or file identity.

## Heartbeat and two-process integration test

The x64 launcher now exposes `MtaNetBridgeWin32PingHelper`. Each heartbeat
carries the current 64-bit session token and a strictly increasing request
sequence. The helper accepts only a correctly sequenced PING for that session
and replies with a PONG carrying the same sequence and token. Unexpected
messages, stale sequences, malformed payloads and transport failures close
the helper loop. The x64 side checks the helper process handle and uses a
bounded pipe-frame receive so a missing PONG does not block indefinitely.

A Windows-only integration test,
`Tests/game_sa_modern_abi/network_bridge_process_integration.c`, starts the
separately built x86 helper from the x64 test process, completes the handshake,
performs five PING/PONG exchanges, and requests graceful shutdown. The Windows
ABI workflow builds the helper with `-A Win32` before running CTest. This is
the first automated test that exercises the actual two-process boundary rather
than only compiling the two endpoints. It still needs a successful Windows
Actions run before it can be called verified.

## Helper process state and bounded recovery

The x64 launcher now exposes an explicit helper state
(`STOPPED`, `STARTING`, `CONNECTED`, `DEGRADED`, `STOPPING`,
`FAILED`). A failed heartbeat marks the channel degraded. The caller can use
`MtaNetBridgeWin32EnsureHelper` to retain a healthy session or reap a failed
process and launch a fresh helper with a new HELLO handshake and session token.
Recovery is bounded by the caller-supplied attempt count and uses a short,
increasing delay between failed launches; it never retries indefinitely.
`restart_count` records successful recoveries during the current helper
lifecycle. The Windows process integration test now terminates the helper
deliberately, verifies that recovery establishes a new session, and sends a
post-restart heartbeat. This test still requires a successful Windows Actions
run before runtime behavior can be considered verified.

The fake SEND_PACKET path now requires the canonical packet metadata prefix
defined in `x64_bridge_protocol.h`. The process integration test sends a
binary 128-bit packet with explicit ID/priority/reliability/ordering metadata,
checks the returned bytes, and verifies that invalid packet IDs and enum
values are rejected by the x64 wrapper before transmission.


The helper now implements a deliberately isolated fake backend. A zero-length
`START_NETWORK` or `STOP_NETWORK` request receives a one-byte successful
`RESULT`. Once started, `SEND_PACKET` returns the exact payload as
`PACKET_RECEIVED`, preserving the request sequence and enforcing the protocol
payload ceiling. Requests in an invalid backend state are rejected by closing
the helper session. The x64 integration test exercises start, binary packet
echo (including zero and high-bit bytes), stop, then deliberately crashes and
restarts the helper and verifies a fresh heartbeat. This is a transport and
state-machine proof only; it is not a real network connection and does not
load or emulate the official `netc.dll`.

The detailed CNet method-group mapping, bitstream ownership rules and
proposed packet metadata contract are documented in
[`docs/x64-cnet-adapter-contract.md`](x64-cnet-adapter-contract.md).

## Candidate process architecture

1. Keep the MTA Core, modern game module, renderer and gameplay callbacks in
   the x64 host.
2. Run a small dedicated x86 helper process that loads the official x86
   `netc.dll` and owns its `CNet` instance.
3. Build an x64 `netc.dll` compatibility module exporting the same initializer
   and compatibility-check entry points expected by `CCore::CreateNetwork`.
   It implements the existing CNet ABI locally and forwards operations to
   the helper.
4. Use a versioned named-pipe control channel for process startup, handshake,
   shutdown and low-frequency control. Use shared-memory queues plus events
   for packet payloads and high-frequency traffic; avoid one synchronous
   cross-process round trip for every bitstream operation.
5. Keep all MTA callbacks on the x64 Core thread. The IPC worker only validates
   and queues messages; the Core drains the queue during its normal pulse.
6. Represent bitstreams as local x64 byte buffers. SendPacket transmits the
   packet ID, priority, reliability, ordering mode and a bounded byte payload.
   Received packets are reconstructed as local bitstreams before invoking
   the registered packet handler.
7. Give every request a sequence number and bounded payload length. Define
   explicit timeout, cancellation, disconnect and helper-crash behavior.
   Reject unknown protocol versions and malformed lengths.

## Implementation gates

- First prove helper startup, version negotiation, shutdown and crash recovery
  without loading `netc.dll`.
- Then bridge only connection lifecycle and a small echo-packet test using a
  fake x86 backend.
- Add the real `netc.dll` backend only after the transport test is stable.
- Implement packet send/receive and statistics before enabling any MTA
  multiplayer startup.
- Implement HTTP download and binary-file interfaces separately; do not report
  the client as playable while resource downloads or callbacks are stubbed.
- Measure packet throughput, latency, CPU usage and queue pressure against a
  native x86 client baseline before adopting the bridge.

## Non-goals

- Do not load x86 `netc.dll` into the x64 host.
- Do not substitute server-side `net_64.dll` for the client module.
- Do not forward raw process pointers, C++ vtables or STL containers.
- Do not call Core callbacks directly from the IPC worker thread.
- Do not remove the Loader's PE architecture validation until a genuine x64
  client network implementation is available.

## Current status

The x64 Core build is now included in the bootstrap workflow, but CI has not
yet supplied a verified successful run. The x86 helper process and protocol-v1 handshake are now implemented as
separate build targets/APIs, but they are not yet wired into Core startup and
have not yet passed an end-to-end Windows runtime test. The helper deliberately
does not load the client network module. The modern host bridge and game module
remain a foundation rather than a playable MTA client; real CNet forwarding,
netc.dll integration and packet transport remain outstanding.


The helper now implements a deliberately isolated fake backend. A zero-length
`START_NETWORK` or `STOP_NETWORK` request receives a one-byte successful
`RESULT`. Once started, `SEND_PACKET` returns the exact payload as
`PACKET_RECEIVED`, preserving the request sequence and enforcing the protocol
payload ceiling. Requests in an invalid backend state are rejected by closing
the helper session. The x64 integration test exercises start, binary packet
echo (including zero and high-bit bytes), stop, then deliberately crashes and
restarts the helper and verifies a fresh heartbeat. This is a transport and
state-machine proof only; it is not a real network connection and does not
load or emulate the official `netc.dll`.

The detailed CNet method-group mapping, bitstream ownership rules and
proposed packet metadata contract are documented in
[`docs/x64-cnet-adapter-contract.md`](x64-cnet-adapter-contract.md).

## Candidate process architecture

1. Keep the MTA Core, modern game module, renderer and gameplay callbacks in
   the x64 host.
2. Run a small dedicated x86 helper process that loads the official x86
   `netc.dll` and owns its `CNet` instance.
3. Build an x64 `netc.dll` compatibility module exporting the same initializer
   and compatibility-check entry points expected by `CCore::CreateNetwork`.
   It implements the existing CNet ABI locally and forwards operations to
   the helper.
4. Use a versioned named-pipe control channel for process startup, handshake,
   shutdown and low-frequency control. Use shared-memory queues plus events
   for packet payloads and high-frequency traffic; avoid one synchronous
   cross-process round trip for every bitstream operation.
5. Keep all MTA callbacks on the x64 Core thread. The IPC worker only validates
   and queues messages; the Core drains the queue during its normal pulse.
6. Represent bitstreams as local x64 byte buffers. SendPacket transmits the
   packet ID, priority, reliability, ordering mode and a bounded byte payload.
   Received packets are reconstructed as local bitstreams before invoking
   the registered packet handler.
7. Give every request a sequence number and bounded payload length. Define
   explicit timeout, cancellation, disconnect and helper-crash behavior.
   Reject unknown protocol versions and malformed lengths.

## Implementation gates

- First prove helper startup, version negotiation, shutdown and crash recovery
  without loading `netc.dll`.
- Then bridge only connection lifecycle and a small echo-packet test using a
  fake x86 backend.
- Add the real `netc.dll` backend only after the transport test is stable.
- Implement packet send/receive and statistics before enabling any MTA
  multiplayer startup.
- Implement HTTP download and binary-file interfaces separately; do not report
  the client as playable while resource downloads or callbacks are stubbed.
- Measure packet throughput, latency, CPU usage and queue pressure against a
  native x86 client baseline before adopting the bridge.

## Non-goals

- Do not load x86 `netc.dll` into the x64 host.
- Do not substitute server-side `net_64.dll` for the client module.
- Do not forward raw process pointers, C++ vtables or STL containers.
- Do not call Core callbacks directly from the IPC worker thread.
- Do not remove the Loader's PE architecture validation until a genuine x64
  client network implementation is available.

## Current status

The x64 Core build is now included in the bootstrap workflow, but CI has not
yet supplied a verified successful run. The x86 helper process and protocol-v1 handshake are now implemented as
separate build targets/APIs, but they are not yet wired into Core startup and
have not yet passed an end-to-end Windows runtime test. The helper deliberately
does not load the client network module. The modern host bridge and game module
remain a foundation rather than a playable MTA client; real CNet forwarding,
netc.dll integration and packet transport remain outstanding.
