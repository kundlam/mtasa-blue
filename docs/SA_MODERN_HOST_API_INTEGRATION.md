# sa_modern host-side integration map

Status: source-level integration audit only. Nothing in this document means the host export has been added to Almamu/sa_modern. The MTA-side resolver/validator lives in this repository; the host implementation must be developed in a fork of sa_modern.

## Verified host lifecycle seams

The current sa_modern source already embeds gtasamf using a versioned C ABI. That is a useful implementation precedent, but the MTA API remains separate and must not reuse gtasamf's modding API as if it were the engine SDK.

| sa_modern source | Existing behaviour | MTA bridge use |
|---|---|---|
| `src/Game/win/osw.cpp::WinMain` | Starts gtasamf after `isAlreadyRunning()` and before `RsEventHandler(rsINITIALIZE)`; cleans it through `EndBeforeLoop()` on early exits. | Export `MTA_SaModern_GetApi` from the executable. Construct/own the host API state for the process lifetime. Bootstrap and shutdown ordering must be integrated with every early-return path. |
| `src/Game/Core/Game.cpp::CGame::Process` | Calls `gtasamf_embed_frame()` at the start of each game frame, before `CPad::UpdatePads()`. | Invoke the registered MTA frame-begin callback on the game thread. Snapshot frame data once per frame. |
| `src/Game/Core/Game.cpp::CGame::Shutdown` | Calls `gtasamf_embed_game_end()` at shutdown. | Notify the MTA host that the engine is shutting down before engine-owned objects become invalid. |
| `src/Game/Core/Game.cpp::CGame::ShutDownForRestart` | Also sends the gtasamf game-end notification before restart teardown. | Notify MTA before a game restart; distinguish a world restart from process shutdown in the bridge state. |
| `src/Game/Core/Main.cpp` | Draws the HUD and owns the central game rendering flow. | Add a renderer callback only after selecting an exact safe render phase; do not assume the D3D9-only MTA hooks apply to Vulkan. |
| `src/Game/Core/Timer.h` / `.cpp` | Exposes frame counter, game clocks, elapsed milliseconds and time-step values. | Populate frame number, game delta and elapsed time without exposing CTimer or other C++ types across the ABI. |

## Bootstrap sequence

1. The executable starts and resolves its data/user paths through the existing Windows startup.
2. The executable-owned MTA API table becomes available from `MTA_SaModern_GetApi`; its initial state is `STARTING`.
3. MTA Core is loaded inside the same x64 process. It resolves the exported table using `MtaSaModernLoadApiFromModule(nullptr, ...)`.
4. The MTA adapter registers callbacks through `set_callbacks`.
5. The host reports `READY` only after the actual game/render initialization point has been verified. This point must be confirmed against the full startup path; do not equate gtasamf's `STARTUP_OUTCOME: ready` with game-engine readiness.
6. Each `CGame::Process` frame calls the MTA frame callback on the game thread.
7. Shutdown and restart paths notify MTA before invalidating game-owned references, and the Core is stopped before process teardown.

The exact engine-ready point remains an implementation decision to verify in the host fork. The early gtasamf start in `WinMain` proves that a host API can exist before engine initialization; it does not prove that the engine is ready at that point.

## MTA adapter scope

The current MTA SDK contract in `Client/sdk/game/CGame.h` contains 137 pure virtual methods. A concrete `CGame` adapter must implement the full vtable even if the first runtime milestone supports only a subset. Returning success from empty stubs would make the client appear initialized while leaving gameplay calls unsupported; the adapter must instead return explicit failure/default behaviour and gate dependent MTA subsystems until their operations exist.

The current Premake layout is also explicit: the root workspace offers an x64 platform, but `Client/core`, `Client/game_sa`, `Client/multiplayer_sa`, `Client/loader` and `Client/mods/deathmatch` mark non-x86 builds as `ExcludeFromBuild`. `Client/sdk` itself is excluded from build as a header-only project. Enabling the platform selector alone therefore does not produce an x64 MTA client. The bridge work needs a new x64 game adapter target and a separate, carefully scoped Core port; the retail game adapter must remain x86-only.

The adapter should be introduced in stages: (1) prove that the x64 game module loads and resolves the host ABI; (2) implement lifecycle, timing and pause/state calls; (3) implement streaming and local-player essentials; (4) add remote ped/vehicle/object operations; (5) enable MTA subsystems only as their dependencies are genuinely supported. Multiplayer hooks that assume retail absolute addresses must be replaced with host callbacks, not re-enabled on x64.

## First supported capability set

The first host implementation should advertise only capabilities whose operations are truly implemented:

- `LIFECYCLE`: runtime state, callback registration and world pause contract.
- `FRAME_CALLBACKS`: frame information and frame callbacks.
- `LOCAL_PLAYER` (read-only): generation-checked local-player handle and world-state snapshot. No ped creation or mutation is enabled yet.

Do not advertise local player, remote entity, streaming or remote input capabilities until each operation has a real implementation and tests. In particular, never report success from a placeholder that does not mutate the game.

## ABI and threading rules

- The export has C linkage and the exact symbol `MTA_SaModern_GetApi`; Windows x64 calling convention is explicit in the shared header.
- Return a stable, process-lifetime API table. The table and every function pointer remain valid until the host's shutdown callback completes.
- Validate `requested_abi_version` and `caller_struct_size`; never read beyond a caller-provided structure size.
- Game mutations and lifecycle/frame callbacks run on the game main thread unless an individual API entry is documented otherwise.
- The host owns the engine objects. The MTA side receives opaque 64-bit handles only, never raw `CEntity*`, `CPed*`, RenderWare pointers or C++ class instances.
- Entity handles must include generation checking to prevent a recycled pool slot from reviving a stale MTA handle.
- Register, replace and unregister callbacks with defined re-entrancy and shutdown behaviour.
- The MTA API's error codes are meaningful: unsupported work must return `MTA_SAMODERN_UNSUPPORTED`, a wrong-thread call must return `MTA_SAMODERN_WRONG_THREAD`.

## Why this has not been committed to sa_modern

The GitHub connection currently has read access, not push access, to `Almamu/sa_modern`. Its source has been inspected, but a host implementation cannot be committed there from this repository connection. The MTA-side consumer code and tests are committed to `kundlam/mtasa-blue` on `dev/x64-client-port`; host implementation must be made in a fork of `Almamu/sa_modern` before the two sides can be built and tested together.
