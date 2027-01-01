# x64 CNet adapter contract

## Scope

This document defines the boundary between the x64 Core-side compatibility
object and the x86 helper process. The helper's current fake backend proves
framing, request sequencing, lifecycle and byte-preserving packet echo only.
It does not load `netc.dll`, instantiate the official CNet implementation or
provide a real server connection.

The source of truth for the local C++ ABI remains
`Client/sdk/net/CNet.h`, `Shared/sdk/net/bitstream.h` and
`Shared/sdk/net/CNetHTTPDownloadManagerInterface.h`. The C++ objects and
callbacks stay local to their owning process; only explicit wire values cross
the named pipe.

## CNet method groups and implementation gates

| Method group | CNet surface | Bridge requirement |
| --- | --- | --- |
| Lifecycle | `StartNetwork`, `StopNetwork`, `DoPulse`, `Shutdown`, `Reset` | Explicit requests, state transitions and bounded replies. |
| Readiness | `IsReady`, `IsConnected` | Cached state updated by helper events; no raw C++ state crosses IPC. |
| Traffic shaping | `SetFakeLag` | Fixed-width loss, latency and bandwidth fields. |
| Readiness | `IsReady`, `IsConnected` | A GET_NETWORK_STATE request returns two validated boolean bytes. |
| Packet dispatch | `RegisterPacketHandler`, `SendPacket` | Handler remains x64-local; packet bytes and metadata are serialized. |
| Bitstreams | `AllocateNetBitStream`, `DeallocateNetBitStream` | Implement a local x64 bitstream; transfer only final bytes and bit count. |
| Endpoint | `SetClientPort`, `GetConnectedServer`, `GetLocalIP` | UTF-8 strings with explicit lengths and bounded storage. |
| Statistics | `GetNetworkStatistics`, `GetPacketStats`, `GetPing`, `GetTime` | Fixed-layout wire records; never serialize native structs by memory copy. |
| Identity and errors | `GetSerial`, `GetConnectionError`, `SetConnectionError`, `GetExtendedErrorCode`, `GetStatus`, `GetDiagnosticStatus` | Bounded strings and fixed-width error values. |
| Versioning | `SetServerBitStreamVersion`, `GetServerBitStreamVersion`, `GetNetRev`, `GetNetRel` | Explicit version fields, validated before packet interpretation. |
| Validation | `VerifySignature`, `CheckFile`, `ValidateBinaryFileName` | Separate bounded requests; file contents and names require length limits. |
| Binary and crash support | `AllocateBinaryFile`, `EncryptDumpfile`, `DeobfuscateScript`, `PostCrash`, `SendTo` | Separate later milestone; file handles, pointers and socket handles are process-local. |
| HTTP | `GetHTTPDownloadManager` and its queue/status/cancel methods | Separate asynchronous request IDs and completion events; callback pointers never cross IPC. |
| Legacy variadic stubs | `ResetStub` overloads | Must be mapped to explicit operation codes or safely handled as local no-ops only after caller audit. |

The virtual method order and signatures must remain exactly as declared by the
existing headers. Do not insert bridge-specific virtual methods into the
existing interface. The compatibility object must implement the existing ABI
and delegate internally to the transport.

## Packet wire payload v1 proposal

The existing frame header supplies message type, payload length and sequence.
The following payload layouts are the intended first real packet contract;
all integer fields are little-endian and all reserved fields must be zero.

### START_NETWORK

- `server_host_length`: u16 byte count, 1..255.
- `server_host`: 1..255 printable ASCII bytes, no terminating NUL (DNS
  names should use their ASCII/IDNA form).
- `server_port`: u16.
- `packet_tag_enabled`: u8, only 0 or 1.

The helper must reject whitespace/control bytes, embedded NUL, invalid port
zero, invalid packet-tag flags and payloads whose exact length does not match
the prefix fields. The current fake
backend's zero-length START_NETWORK is a test-only form and must be replaced
before real networking is enabled.

### STOP_NETWORK

Zero-length request. Reply with RESULT and an explicit status byte. A repeated
stop should be treated as an idempotent success only if that behavior is
deliberately retained in both endpoints.

### SEND_PACKET

The metadata prefix is exactly 10 bytes; packet data immediately follows it.

- `packet_id`: u8.
- `priority`: u8, validated against the source enum range.
- `reliability`: u8, validated against the source enum range.
- `ordering_channel`: u8.
- `bit_count`: u32.
- `bitstream_version`: u16, copied from `NetBitStreamInterface::Version()`.
- `packet_data`: exactly ceil(bit_count / 8) bytes.

Reject bit counts that exceed the payload cap, zero bitstream versions,
nonzero unused high bits in the last byte, unknown enum values, and
inconsistent payload lengths. The response/event uses
PACKET_RECEIVED and preserves the original sequence or carries an explicitly
documented correlation ID.

### SET_FAKE_LAG

The payload is exactly 10 bytes:

- `packet_loss`: u16.
- `min_extra_ping`: u16.
- `extra_ping_variance`: u16.
- `kbps_limit`: signed 32-bit value encoded bit-for-bit as u32 little-endian.

The fake backend validates and acknowledges this request but does not simulate
loss, latency or bandwidth. The real helper must apply these values through
the official x86 network implementation.

## Bitstream and ownership rules

`NetBitStreamInterface` has a broad virtual surface: typed and compressed
reads/writes, bit-level operations, vector/quaternion helpers, alignment,
read offsets and version reporting. It is not efficient or safe to mirror each
virtual call through IPC. The x64 side must own a native local bitstream object.
The bridge snapshots its data, used-bit count and version at SendPacket time.
The x86 side reconstructs its own local bitstream before calling the official
network module. Received bytes are reconstructed locally on x64 before invoking
the registered packet handler on the Core thread.

No pointer, reference, C++ object, vtable, STL container, callback, socket or
process handle is a wire value. Any object-like resource is represented by a
bounded integer request ID with explicit create/release semantics and a
session scope. IDs from a previous helper session must never be accepted after
restart.

## Threading and callback rules

- Core-facing CNet calls and packet callbacks execute on the x64 Core thread.
- The IPC worker only validates frames and transfers owned byte buffers.
- Helper events are queued and drained from the normal Core pulse.
- A callback is never invoked while holding the pipe/queue lock.
- Shutdown invalidates outstanding request IDs and drains or cancels pending
  callbacks before local objects are destroyed.
- A helper restart invalidates all session-scoped handles and forces a
  disconnected state until the new helper reports readiness.

## Completion gates

1. Keep the current fake lifecycle and binary echo test green on Windows.
2. Implement and test a local x64 bitstream adapter without changing the
   existing CNet virtual ABI.
3. Add a fake START_NETWORK payload parser and SEND_PACKET metadata parser
   matching the layouts above.
4. Implement helper-side official x86 `netc.dll` loading behind an explicit
   runtime opt-in, with architecture and export validation.
5. Implement real connection state, packet receive delivery and statistics.
6. Implement HTTP, binary-file and crash-reporting paths as separate work.
7. Only then enable multiplayer startup in the x64 Core.

Until these gates pass, the x64 client must not be described as multiplayer
playable. The working Vulkan renderer and fixed server endpoint remain
independent of this network bridge work.


## START_NETWORK wire payload

The fake backend's START_NETWORK request now carries a validated endpoint
payload: a 16-bit host byte length, printable ASCII host bytes, a nonzero
16-bit port and a one-byte packet-tag flag. The portable codec rejects empty
or overlong host names, whitespace/control bytes, port zero, invalid flags
and inconsistent payload lengths. The integration test exercises the fixed
test endpoint `127.0.0.1:22003`; this only validates serialization and does
not open a real network socket.

## Owned bitstream snapshot boundary

The x64 side must never pass a `NetBitStreamInterface*`, its backing buffer,
or allocator ownership to the x86 helper. The initial local boundary is
`Client/sdk/net/x64_bitstream_snapshot.h`:

- captures the exact bit count and `Version()` alongside an owned byte copy;
- bounds data to the bridge's 1 MiB frame limit minus the 10-byte packet
  metadata prefix;
- normalizes unused high bits in the final byte to zero, matching the wire
  codec's canonical-padding rule;
- publishes a new snapshot only after the input has passed validation and the
  copy has completed, so failed captures preserve the previous snapshot;
- supports a zero-bit payload with a nonzero bitstream version.

This is a serialization boundary, not a replacement for the existing
`NetBitStreamInterface` ABI. The eventual CNet adapter still needs to own
local bitstream instances, preserve their reference-counting rules, and copy
incoming packet data into x64-owned instances before invoking registered
packet handlers. The snapshot helper alone does not provide receive delivery,
thread marshalling, or a live network connection.

## Optional x86 netc module preflight

The Win32 helper now supports an explicit diagnostic opt-in through the
inherited environment variable `MTA_NET_BRIDGE_NETC_PATH`. When set, the
helper checks that the specified file is an x86 PE image, loads that exact
path, and verifies that `CheckCompatibility` and `InitNetInterface` are
exported. The module is held only for the helper process lifetime and is
released during normal shutdown.

This is deliberately a preflight only. The helper does **not** call either
export, does not fabricate the x86 Core/module context required by
`InitNetInterface`, and does not claim that a CNet instance exists. Without
the environment variable the existing fake-backend tests and startup path
remain unchanged. A valid preflight is not a real network connection.


## Verified module initialization boundary

The current Core implementation in `Client/core/CCore.cpp` creates the
network module with:

```cpp
CreateModule<CNet>(m_NetModule, "Network", "netc", "InitNetInterface", this);
```

The final argument is the address of the live `CCore` instance. The module
loader itself is a thin in-process wrapper around `LoadLibrary`,
`GetProcAddress` and `FreeLibrary`; it does not provide an RPC or proxy
mechanism. Therefore the x86 helper cannot safely call the export with a
pointer copied from the x64 process. That pointer is neither valid in the
helper address space nor an x86 `CCore` object, and the Core class exposes
many concrete methods and subsystem pointers beyond the public network
interface.

The source-level initialization path also performs more than an export
lookup: after `InitNetInterface` returns, Core calls
`CheckCompatibility`, then immediately queries `GetNetRev`, `GetNetRel`
and `GetSerial`. A helper-side integration must satisfy the complete
startup contract, not merely make `InitNetInterface` return non-null.

The bitstream interface is also reference-counted: `NetBitStreamInterface`
derives from `CRefCountable`. A future x86 implementation must create and
release its own bitstream objects in the helper process; a serialized packet
snapshot is not a substitute for that local object lifetime. Likewise,
`CNetHTTPDownloadManagerInterface` exposes asynchronous callbacks and
request identity, so callback addresses and its native object must remain
process-local.

**Implementation decision:** do not attempt to instantiate the official
module by passing a fabricated, null, or cross-process `CCore*`. The next
valid integration step is to identify the minimum stable Core-facing service
surface used by the proprietary module, then either provide a genuine x86
Core host with those services or keep the official module out of process
behind a deliberately designed C ABI shim. Until that surface is proven,
the existing explicit preflight must remain a load-and-export check only.


## Core interface dependency audit

The public Core contract is declared in
`Client/sdk/core/CCoreInterface.h`. It is not a small network-host
interface: it includes subsystem accessors for GUI, graphics, commands,
XML, localization, web, tray, Discord, FPS limiting and key binds, plus
logging, chat, input, window, rendering, update, crash and configuration
services. The concrete `CCore` passed by the current loader is even broader
and owns module loaders and subsystem state directly.

This confirms that implementing a handful of methods with a small fake
object is not yet a justified compatibility strategy. The proprietary
network DLL may use only a subset, but that subset cannot be established from
the public header alone. The export signature and its actual call graph are
not present in this repository because the installed `netc.dll` is a binary
module. A real host contract therefore requires controlled runtime tracing
or vendor/source-level documentation; guessing based on exported names is
insufficient.

### Integration constraints derived from the headers

- Keep the official `netc.dll` and every object it creates inside one x86
  process. Never transmit a `CCoreInterface*`, `CCore*`, vtable pointer,
  callback, allocator pointer or native handle over IPC.
- If a dedicated x86 host is pursued, its compatibility surface must be
  versioned and explicitly enumerated from observed module calls. Any method
  not implemented must fail deterministically; it must not return fabricated
  subsystem pointers.
- Keep packet handlers and the x64 `CNet` adapter on the Core thread.
  Marshal only owned byte buffers and fixed-width metadata across IPC.
- Do not change the existing `CNet` or `CCoreInterface` virtual layouts to
  accommodate the bridge. Add a separate internal transport/adapter layer.
- Do not enable the x64 Core network startup path until the helper can
  demonstrate the complete initialization contract, compatibility check,
  version/serial queries, clean shutdown and at least one real loopback
  connection using the official module.

The immediate safe milestone remains protocol and adapter development against
the fake backend, while the proprietary module's dependency surface is
investigated independently. The preflight option is diagnostic only and must
not be treated as evidence that the x86 module can be hosted.


## Receive packet snapshot decoder

The owned x64 snapshot utility now has a matching receive-side operation:
`MtaNetBridgeBitStreamSnapshot::DecodePacketPayload`. It validates the full
10-byte metadata prefix and exact payload length through the shared protocol
codec, rejects non-canonical tail padding, and copies packet bytes into
x64-owned storage. Metadata and snapshot outputs are published only after
validation and copying succeed; malformed input leaves both prior outputs
unchanged.

This completes the process-independent byte snapshot boundary in both
directions for packet payloads. It still does not instantiate a concrete
`NetBitStreamInterface`, deliver packet callbacks, or provide a live network
connection. The future Core-thread adapter must reconstruct a real local
bitstream object from the validated snapshot before invoking a registered
packet handler.


## Receive decoder negative-test coverage

The receive snapshot test now exercises the complete packet metadata validation
surface in addition to malformed payload lengths and non-canonical tail bits.
It independently rejects the reserved packet ID, out-of-range priority,
reliability and ordering values, and a zero bitstream version. It also rejects
otherwise-valid metadata followed by an unexpected trailing byte. Each failure
asserts that both the previously published metadata and the owned snapshot
remain unchanged. These tests cover the portable decoder contract only; they
do not establish RakNet wire compatibility or a live netc.dll connection.


## Packet enum and implementation-source audit

The wire metadata ranges are tied to the checked-in client SDK declarations in
`Client/sdk/net/net_common.h`: `NetPacketPriority` is HIGH=0, MEDIUM=1,
LOW=2; `NetPacketReliability` occupies values 0 through 4; and
`ePacketOrdering` is DEFAULT=0, CHAT=1, DATA_TRANSFER=2, VOICE=3. The
bridge's three/five/four value bounds therefore match the declared public
client enums rather than guessed numeric ranges. Keep these values in sync if
the SDK enums ever change.

A source-tree audit of this branch found the public `NetBitStreamInterface`
contract and test-only `MockBitStream`, but no production RakNet `BitStream`
implementation or `CRefCountable` implementation source available to the x64
client target. The test mock explicitly documents incompatible bit ordering,
compressed integer encoding and vector encoding. It must not be promoted to
production. Before implementing the x64 adapter, the exact RakNet revision and
its allocation/reference-counting dependencies must be identified from the
network module build inputs or an authoritative source package. A generic
RakNet release is not sufficient evidence of wire compatibility.
