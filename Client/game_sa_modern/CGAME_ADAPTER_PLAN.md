# x64 CGame adapter architecture

## Verified constraints

- `Client/sdk/game/CGame.h` currently declares 137 pure virtual methods. The interface combines engine services, game lifecycle/time, player and world operations, rendering/audio, streaming, configuration, and MTA-specific hooks.
- `Client/core/CCore.cpp::CreateGame` currently loads the `game_sa` module and resolves `GetGameInterface`. The current startup path assumes the retail game adapter.
- `Client/game_sa/CGameSA.cpp` constructs wrappers around retail San Andreas globals and fixed addresses (for example the player info, camera, pad, weapon table, and game managers). That implementation is not a safe x64 backend and must not be reused by the modern adapter.
- `Client/game_sa_modern` exports a versioned MtaSaModernGame_GetApi table for lifecycle, frame, local-player, mutation, streaming, model references, pad input callbacks, and controller configuration. It remains a narrow runtime bridge, not a CGame implementation.
- The current host ABI provides lifecycle/frame callbacks, pause, local-player snapshots/mutation, model streaming and leased model/TXD references, native pad snapshots/writeback, and effective keyboard/optional-key/mouse/joystick mappings. Remote entity creation/mutation and remote input are not yet available.

## Architectural decision

Do not generate a 137-method class filled with empty methods, fake pointers, or success-shaped defaults. Such a class would satisfy the compiler while allowing existing Core and module code to dereference unsupported services or silently corrupt game state.

The x64 path needs an explicit capability boundary between the generic MTA Core and engine-specific services:

1. Keep the existing x86 `CGame` / `CGameSA` path unchanged.
2. Introduce a modern runtime contract for the small set of services required by the first x64 vertical slice: lifecycle, frame timing, pause, local-player state/mutation, model streaming/leases, and shutdown.
3. Make the Core select the runtime backend at module creation time, rather than loading `game_sa` on x64.
4. Migrate Core and dependent modules to request only the service interfaces they actually need. Do not expose unsupported legacy services as valid pointers.
5. For each legacy operation, record one of: implemented by the host ABI, implemented in the MTA x64 layer, deliberately unavailable with a checked error, or not yet migrated. A caller must not treat an unavailable operation as success.
6. Expand the C ABI only when the host can provide a stable, versioned, ownership-safe implementation. Continue to pass fixed-width C data and opaque handles only; never pass C++ engine objects or raw RenderWare pointers across the DLL boundary.

## First vertical slice

The first milestone should prove a real x64 Core lifecycle without claiming multiplayer readiness:

- Read both module-session lifecycle state and the underlying host runtime state; these are distinct state machines and must not be conflated.
- Load the x64 game module from the Core.
- Attach to the host API and validate ABI version, structure sizes, and required capabilities.
- Receive engine-ready, frame-begin, before-render, and shutdown callbacks on the game thread.
- Read frame timing and pause/unpause through the host API.
- Resolve the local-player handle and read/write only the operations currently supported by the host.
- Acquire and release model references with deterministic ownership.
- Tear down callbacks before unloading the module.
- Keep network/entity replication disabled until remote entities, remote input, and their lifetime rules are implemented.

## Migration inventory

The 137-method interface naturally separates into these groups:

- Engine service accessors: pools, player info, radar, clock, checkpoints, world, camera, pad, audio, stats, tasks, settings, RenderWare, animation, streaming, FX, water, weapons, collision, renderer, and related managers.
- Runtime and lifecycle: system time/frame counter, menu state, start, system state, pause, time scale, FPS/time-step, initialize/reset/terminate.
- Player/world operations: local-player initialization, gravity, game speed, minute duration, blur, ped context, world removal/restoration.
- Game-specific settings: cheats and world-special-property toggles.
- Rendering and asset operations: weapon rendering, shader replacement statistics, model LOD/flags/times, alpha transparency, VSync, asynchronous loading and IPL restream.
- Extension hooks and IDs: weapon/task callbacks, object-group properties, file-ID ranges, validation/checks, and building-pool sizing.

This grouping is an implementation inventory, not a claim that all groups are supported by the current ABI. Each method still needs a caller audit before it can be migrated safely.

## Acceptance criteria

- The x64 build never compiles or links the retail `CGameSA` implementation.
- The x86 build and its `game_sa` module remain unchanged.
- No unsupported getter returns a fabricated non-null object.
- No unsupported mutator silently reports success.
- Module unload is impossible while host callbacks remain registered.
- The first vertical slice has automated ABI/lifecycle tests and a live Windows x64 smoke test against the actual host executable.

## Core module-session ownership correction (2026-12-29)

The Core attachment entry point must not call the modern module's `Start()` or `Stop()` exports. The module session is started and stopped by the `sa_modern` host process; `MtaSaModernCoreInputRuntime` explicitly borrows the loaded module handle and attaches only after the host has made the session ready. The Core therefore acquires its own DLL reference with `CModuleLoader`, binds the exported API table, registers its input observer, unregisters that observer during shutdown, and releases only its own DLL reference. This avoids double-starting or stopping a host-owned session. If callback removal fails, the Core retains both the callback owner and its DLL reference rather than unloading code still reachable by the host.

The current Core method is named AttachModernGameModule to reflect this ownership boundary. CCore::DoPostFramePulse polls MTA_SAMODERN_MODULE at one-second intervals, attaches only after the module reports READY or RUNNING, and updates gameplay activation from the Core game state. CKeyBinds registers and unregisters actual CGTAControlBind instances with the modern adapter, routes physical key transitions, mirrors programmatic state changes and focus loss, and keeps legacy x86 processing under the non-modern branch. The Core target remains excluded for x64 pending migration of its remaining legacy CGame dependencies.

## Newly verified Core build gate

The current Premake project explicitly excludes `Client/core` for every architecture other than x86 (`filter "architecture:not x86" / ExcludeFromBuild`). The Core project therefore does not currently produce an x64 DLL, even though the workspace offers an x64 platform and the modern bridge SDK/module are x64-only.

This is a prerequisite ahead of switching `CCore::CreateGame`: first make the Core project compile as x64 without pulling in the retail `game_sa` implementation, then link the modern module client SDK, then add a separate modern-runtime ownership path. The x64-only Premake link/include dependency on `game_sa_modern_bridge` is now prepared, but the Core's existing `architecture:not x86` exclusion remains in place. Do not remove that filter blindly: the Core contains Direct3D 9, legacy module-loader, and widespread `m_pGame` call sites that must be audited for x64 behavior.

The module client SDK now has a validated `MtaSaModernGameModuleClient` facade. It can bind a versioned API table or resolve `MtaSaModernGame_GetApi` from an already loaded Windows module handle. `CModuleLoader` now exposes its `HMODULE` through a read-only accessor so the future Core loader can pass the exact loaded module to this facade without taking a second module reference. The facade does not own the module handle and does not start/stop the host session unless explicitly asked.

## First-pass Core call-site audit (2026-12-29)

A targeted source audit was performed before changing the x64 build gate. The following direct dependencies were confirmed in the Core project:

| File | Legacy dependency | Migration implication |
|---|---|---|
| `CCore.cpp` | `GetSystemState`, `IsAtMenu`, `GetControllerConfigManager`, `GetSettings`, `GetGameVersion`, `Terminate`, `DisableVSync` | Startup, teardown, menu gating, settings and display policy need explicit runtime services. |
| `CModelCacheManager.cpp` | `GetStreaming`, `GetModelInfo`, `GetWorld()->GetCurrentArea()` | Requires a model/streaming service and an explicit interior/area query; model leases alone do not replace the legacy model-info API. |
| `CSettings.cpp` | Repeated `GetSettings()` and `GetControllerConfigManager()` access | This is a broad settings/controller integration, not a single adapter shim. Inventory the exact methods before defining the new settings contract. |
| `CMainMenu.cpp` | Obtains and uses a `CGame*` | Menu startup and game-state presentation must consume narrow state queries rather than a legacy engine pointer. |
| `CModManager.cpp` | `GetGame()->Reset()` | Mod reset needs a lifecycle operation with defined semantics. |
| `Graphics/CGraphics.cpp` | `GetSettings()->GetAspectRatioValue()` | Rendering configuration needs a stable settings query; this is separate from the host renderer backend. |
| `CVersionUpdater.cpp` | `GetSettings()` | Version migration currently writes through legacy game settings and needs a dedicated configuration boundary. |

The Core implementation itself has a small number of direct call sites, but the dependent modules above show why replacing only `CCore::CreateGame` or adding a thin `CGame*` facade would be unsafe. In particular, `CSettings.cpp` and `CModelCacheManager.cpp` reach into legacy service objects and need method-level audits.

### Immediate migration order

1. Introduce a Core-owned modern runtime/session object alongside the existing `CGame*`; do not reinterpret a modern API table as a `CGame` object.
2. Migrate lifecycle and state consumers first: `CCore`, `CModManager`, and the menu's state checks. Keep unsupported operations explicit.
3. Define dedicated settings and controller contracts from the exact methods used by `CSettings.cpp`, `CVersionUpdater.cpp`, `CMainMenu.cpp`, and `CGraphics.cpp`. Do not add a generic settings capability until its data ownership and persistence rules are known.
4. Migrate model cache consumers against the modern model-reference API, preserving lease ownership and replacing direct `CModelInfo*` assumptions with supported metadata queries.
5. Only after these call sites are migrated should the x64 Core build exclusion be reconsidered. The x86 `CGameSA` implementation and existing x86 path remain unchanged.

This is a targeted first-pass audit, not a complete repository-wide call-site inventory. The next audit pass must search every Core translation unit and all modules that call `CCore::GetGame()` before enabling the x64 Core target.

## Expanded Core call-site audit

The second pass confirmed additional direct consumers. These are not theoretical interface dependencies; they are live call sites in the current Core source:

| File | Legacy operations used | Required boundary |
|---|---|---|
| `CChat.cpp` | `GetSettings()` | Audio/chat volume settings service. |
| `CCommandFuncs.cpp` | `GetHud()->IsDisabled()`, `GetHud()->Disable()` | HUD visibility capability, or remove this GTA-specific command on the modern backend. |
| `CGUI.cpp` | `GetSystemState()` | Runtime state query; should not require a `CGame*`. |
| `CJoystickManager.cpp` | `GetSystemState()`, `GetPad()`, vibration duration/frequency | Input/rumble service. It also writes to a fixed retail address at `0xBA6748 + 0x20`; this code must remain excluded from the modern x64 path until replaced. |
| CKeyBinds.cpp | Legacy branch: GetPad(), GetSystemState(), GetPools()->GetPedFromRef(), GetControllerConfigManager() | The modern branch now uses the host pad callback, local-player entity flags and versioned controller mapping query. The legacy fallback is retained only for x86. |

After the input migration, the remaining direct Core dependencies are lifecycle/runtime state, game settings and presentation, HUD, world area, streaming/model metadata, vibration, and other multiplayer/gameplay services. Controller mappings, local-player context and pad composition now have narrow host APIs; they should not be reintroduced through a broad CGame adapter.

### x64-specific blockers discovered

- `CJoystickManager::SyncGtaVibrationPref` writes to a fixed retail game address. The write is now compile-time guarded to x86 (`_M_IX86` / `__i386__`); the modern x64 host still needs an explicit vibration API.
- The modern CKeyBinds path no longer dereferences retail CPad, CPools, CPed, task-manager or controller-config objects for pad composition/default control mapping. It uses host snapshots and flags. The x86 fallback still contains those calls.
- `CCommandFuncs::HUD` assumes a retail HUD object. It needs a capability-aware implementation or a deliberate unsupported result.
- `CSettings` and `CVersionUpdater` are broad consumers of `CGameSettings`; a method-level inventory is required before defining a stable settings ABI.
- `CModelCacheManager` assumes direct `CModelInfo*` and `CStreaming*` access. The existing model-reference API handles lifetime, but it does not yet expose all metadata and world queries those callers require.

The current scan covers the main Core implementation and a targeted set of high-dependency Core translation units. It is still not a complete repository-wide search; do not treat this list as proof that no other `GetGame()` call sites exist.


### Retail-address safety guard

The fixed-address write in `CJoystickManager::SyncGtaVibrationPref` is now compiled only for 32-bit x86. On other architectures the function deliberately does nothing; this is not a replacement vibration implementation. The x64 backend must not infer game rumble state until a versioned host input/vibration capability exists.

## Local pad bridge and frame timing seam

The first local-input transport is now implemented across the host ABI and the MTA game-module ABI:

- `MtaSaModernControllerState` is a fixed C structure containing the 24 signed 16-bit controller values used by the retail/MTA `CControllerState`. The host compile has a size assertion against its native `CControllerState`.
- `get_local_pad_state` snapshots `CPad::GetPad(0)->NewState`; `set_local_pad_state` writes those values back to the same native state. Both operations require the host main thread and a READY/RUNNING runtime.
- The host dispatches `on_pad_updated` immediately after `CPad::UpdatePads()` in `CGame::Process()`. This is the safe injection window: native keyboard/controller capture has completed, but gameplay processing has not yet consumed the resulting state.
- The callback is forwarded through `MtaSaModernGameSession` and can be registered after the module has started through the module API's `set_callbacks` entry point. Re-registration goes through the host callback API to enforce the host main-thread contract.
- The new `LOCAL_PAD_INPUT` and `PAD_UPDATE_CALLBACK` capability bits are advertised separately. Module startup requires both; an older host that lacks them fails closed instead of silently claiming input support.

This is now connected to the guarded Core input integration. CKeyBinds attaches its adapter to the module client, obtains vehicle/dead/aiming/detonator/vehicle-entry flags from the local-player snapshot, and obtains all configured control keys through the host controller manager, and reads frontend/menu/gameplay/pause/cutscene state through the versioned host game-state capability. The remaining game-settings and full CGame lifecycle/UI call sites still block the x64 Core build.

The pad bridge also exposes `set_local_pad_previous_state`. The typed adapter's `SnapshotCurrentAsPrevious()` mirrors the important part of `CPadSA::GetCurrentControllerState` followed by `SetLastControllerState`: it snapshots the current native state and updates the previous-state slot before MTA control processing. This preserves the expected old/new controller-state relationship without exposing the host's `CPad` object.

## Typed post-pad-update input bridge

The x64 SDK now has a callback bridge that connects the host's post-`CPad::UpdatePads()` notification to a typed MTA handler:

- `MtaSaModernInputBridge` registers only the `on_pad_updated` observer through the versioned game-module client.
- It requires lifecycle, frame-callback, local-pad-input, and pad-update-callback capabilities. Missing any one of these returns an explicit unsupported result.
- On each callback it reads the host's current pad snapshot, writes that exact snapshot to the previous-state slot, invokes the consumer on the host game thread, writes the modified state back, and synchronizes horn history.
- The bridge does not own the module or its client. The owner must successfully unregister it before destroying the bridge or unloading the module. A failed unregister leaves the bridge registered and must be treated as a shutdown blocker.
- The callback bridge and the raw pad adapter have independent tests. The pad adapter test now checks all 24 controller fields, and the callback test verifies callback registration, user/frame forwarding, previous-state preservation, state mutation, horn synchronization, and unregister behavior.

This transport is now wired to the guarded CKeyBinds event path. Its modern DoPostFramePulse branch handles default-bind readiness, vehicle-domain transitions and mouse-wheel release without composing a retail pad or querying ped/task objects; the host pad callback owns composition. The legacy implementation remains unchanged under #else for x86.

### Build-system correction

The x64 SDK Premake file had a missing comma between `MtaSaModernGameModuleClient.cpp` and `MtaSaModernPadAdapter.h`; this has been corrected. The SDK project now includes the pad adapter and input callback bridge sources. The CMake ABI suite builds and registers the input-bridge, control-composer, and end-to-end input-controller test executables.

## Local-player gameplay context flags

The existing `MtaSaModernEntityState::flags` field now has a shared, fixed-width bit contract in both host and MTA ABI headers:

- `MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE`
- `MTA_SAMODERN_ENTITY_FLAG_AIMING_GUN`
- `MTA_SAMODERN_ENTITY_FLAG_DEAD`
- `MTA_SAMODERN_ENTITY_FLAG_DETONATOR_EQUIPPED`
- `MTA_SAMODERN_ENTITY_FLAG_ENTERING_VEHICLE`

The host derives these from the native player's ped flags, current weapon slot, ped state, and health while producing the local-player snapshot. This is additive use of the existing `flags` field; it does not change the entity-state structure size or ABI version. The module-client test now verifies that the flags survive the typed client boundary.

The host snapshot now includes the legacy decision inputs used by the modern composer: in-vehicle, aiming-gun, dead, detonator-equipped and entering-vehicle flags. The actual configured controller mappings are available through the new capability. The modern CKeyBinds::DoPostFramePulse branch consumes those services and leaves pad composition to the host callback; the old ped/task implementation remains in the x86 fallback.

## Modern control composition prototype

The x64 SDK now contains an engine-independent `MtaSaModernControlComposer`, a bounds-checked `MtaSaModernControlState` store, a typed `MtaSaModernLocalPlayerContext` reader, and an `MtaSaModernInputController` that connects them to the host pad-update callback.

- The context reader obtains the local-player handle and entity snapshot through the validated module client, then exposes only the gameplay-active input and host entity flags. It does not expose a `CPed*`, task manager, or other engine pointer.
- `MtaSaModernControlState` stores the 44 logical control booleans independently of the Core and provides a frame-copy operation; out-of-range indices are rejected.
- The composer translates the existing 44-entry `g_bcControls[]` state layout into the fixed-width modern controller snapshot. It covers foot and vehicle mappings, opposing-key arbitration, detonator fire suppression, aiming/zoom behavior, jump suppression while entering a vehicle or aiming, dead-player neutralization, and horn/radio fields.
- Composition is deliberately pure: it does not read keyboard state, invoke Lua handlers, access `CCore`, apply joystick axes, or mutate the live pad.
- `MtaSaModernInputBridge` now exchanges the fixed-width `MtaSaModernControllerState` directly instead of exposing the legacy `CControllerState` type. It snapshots host input as previous state, invokes the modern handler, writes the composed state, and updates horn history.
- `MtaSaModernInputController` owns the complete callback pipeline: final logical control states, gameplay-active gating, local-player context, composition, and pad writeback. It is game-thread-only and must be successfully unregistered before destruction. Copy and move are disabled to protect the callback's user pointer.
- gameplayActive is supplied by the MTA-side caller. Host READY/RUNNING is not treated as a substitute for frontend/gameplay state; the Core now reads this from the versioned host game-state capability, which includes frontend/menu, local-player, cutscene and pause flags.
- The control indices are aligned to the current `g_bcControls[]` ordering in `CKeyBinds.cpp`; any future change to that table must update the composer and its tests together.

The input controller now has a guarded CKeyBinds producer: actual per-bind IDs are registered with MtaSaModernCoreKeyBindAdapter, physical key events pass through the key-event router, and existing control bind state changes/focus loss are mirrored into the binding tracker. GUI, key-stroke veto, cursor and mouse-wheel policy are evaluated in the Core before state is applied. Joystick/mouse analog axes still require their own migration. The x64 Core build exclusion remains in place.


## Per-binding state and multi-bind aggregation

The modern SDK now has an allocation-free `MtaSaModernControlBindingState` tracker:

- Each configured bind has a stable caller-supplied ID and one logical GTA-control index.
- Multiple binds may target the same control. The control is active if any assigned bind is both enabled and pressed (OR aggregation).
- Releasing one bind cannot clear a control while another bind remains pressed.
- Disabling a bind suppresses it without discarding its physical pressed state; re-enabling it restores the contribution if it is still held.
- Global enable/disable, focus-loss style pressed-state reset, unbind, and clear operations are explicit.
- The tracker has a fixed capacity of 256 bindings, performs no dynamic allocation, validates control indices, and is game-thread-only.

`MtaSaModernInputController` now accepts individual bind updates through `BindControl`, `SetBindingPressed`, `SetBindingEnabled`, and `UnbindControl`. It merges those states with any already-aggregated logical states immediately before composition. Leaving gameplay resets held states to prevent stuck controls. The controller tests now exercise two separate bindings mapped to forward, including the case where one is released while the other remains held.

The tracker is now connected to the guarded CKeyBinds hook: each live GTA control bind receives a stable generated ID and its key/control association is registered on the game thread. Key-down/up, bind enablement, focus loss and global control enablement are forwarded into the adapter; GUI/cursor/key-stroke and mouse-wheel policy remains in CKeyBinds before events reach the tracker. The Core is still excluded for x64, so this source-level integration has not yet been compiled as part of a full x64 Core target.


### Alignment with legacy `CKeyBinds` semantics

A follow-up source inspection of `CKeyBinds::CallGTAControlBind`, `GetMultiGTAControlState`, `SetControlEnabled`, `SetAllControlsEnabled`, and `OnLoseFocus` refined the modern tracker contract:

- Legacy aggregation is by `eControllerAction`, not by the address of an individual bind. The modern control index represents that logical action slot, so multiple bind IDs targeting one index are OR-aggregated.
- A bind's pressed state is recorded even when the target gameplay control is disabled. The control-level enabled flag gates whether the aggregate reaches the composed pad state. Re-enabling a control makes a still-held bind contribute again, matching the legacy reset/rebuild behavior.
- Per-bind activity and per-control gameplay enablement are separate concepts. The tracker exposes `SetEnabled` / `SetAllEnabled` for individual binding activity, and `SetControlEnabled` / `SetAllControlsEnabled` for the logical GTA-control gate.
- Focus loss in the legacy path synthesizes key-up transitions through `ProcessKeyStroke`; the modern producer should do the same for every active bind, or call `ResetBindingStates` as a fail-safe when the source key state is no longer trustworthy.
- GUI focus, cursor visibility/toggle policy, key-stroke vetoes, and mouse-wheel zoom suppression are evaluated in `ProcessKeyStroke` / `CallGTAControlBind`. They remain producer responsibilities and must be applied before calling `SetBindingPressed`. The modern tracker deliberately does not pretend to know window or GUI state.


### Key-event policy extraction

A pure `MtaSaModernKeyEventPolicy` now models the GTA-control decision gate from `CKeyBinds::ProcessKeyStroke`:

- The key-stroke hook's allow/veto result gates both key-down and key-up transitions.
- Menu visibility always blocks gameplay key-down, even for keys marked ignored-by-GUI.
- Console/chat/GUI input blocks key-down unless the key is explicitly ignored by GUI.
- Key-up is allowed through GUI and cursor capture when the key-stroke hook allows it, preventing ordinary focus transitions from trapping a held control.
- A forced cursor blocks key-down only when cursor controls are toggled on.
- Mouse-wheel zoom transitions are excluded from pad composition, while other mouse-wheel-bound controls remain eligible.
- The helper also reproduces the legacy classification of F1-F12 and mouse buttons for the console-input argument passed to the key-stroke handler.

The controller exposes `ApplyBindingKeyEvent`, which accepts an individual binding ID, the key transition, and a context already evaluated by the Core. It applies the pure policy and then updates the binding tracker. This is an integration seam, not a direct `CKeyBinds` hook: the x64 Core remains excluded, and the caller must still derive menu/console/chat/GUI/cursor state and call the existing key-stroke handler in the correct order. The helper does not invoke Lua or command/function binds.


### Control-index audit correction

A direct comparison of all 44 `g_bcControls[]` entries against the legacy `DoPostFramePulse` assignments confirms:

- Index 34 is `vehicle_mouse_look`; the legacy post-frame pad composer does not read it into a controller field.
- Indices 35-38 are `special_control_left`, `special_control_right`, `special_control_down`, and `special_control_up`. The legacy pad path maps them to right-stick X/Y axes.
- The modern composer now names these entries by their actual GTA control actions and retains compatibility aliases for the earlier mouse-look names. The pad output remains the legacy right-stick mapping.
- The 44-entry index layout has been checked against the actual Core table; no index shift is introduced.


The cursor-capture edge is also explicit: the legacy Core clears logical GTA control states only when the cursor transitions from not-forced to forced while cursor controls are toggled. `MtaSaModernInputController::HandleCursorVisibilityTransition` reproduces that edge and resets both direct logical states and pressed bind contributions. It does not continuously disable controls while the cursor remains visible.


The per-bind key-event entry point also preserves the legacy exception for `RADIO_USER_TRACK_SKIP`: `CKeyBinds::CallGTAControlBind` ignores this action before updating bind/control state. The modern keyboard-event path now rejects it, while the pure pad composer still retains the field for any future non-keyboard producer that legitimately supplies it.


### Physical key event router and wheel pulse handling

The SDK now includes `MtaSaModernKeyEventRouter`, which owns the mapping from opaque stable key tokens to configured GTA control binding IDs:

- One physical key event is fanned out to every registered, active GTA-control bind using that key token, preserving the legacy loop over all matching `m_binds`.
- Key GUI-ignore metadata is stored with the key token and must agree across all binds using that token, matching `SBindableKey::bIgnoredByGUI` ownership.
- The caller supplies the result of the key-stroke veto hook and the current menu/GUI/cursor state. The router does not attempt to dispatch command binds, function binds, Lua callbacks, or web input.
- Focus loss resets held gameplay control binds without deleting their registered mappings.
- Deactivating a bind clears its held state so reactivation cannot resurrect a key that was released while inactive.
- The router is fixed-capacity and game-thread-only. The Core adapter must translate the `SBindableKey` identity to a stable, collision-free token; raw pointers must not cross the ABI.

Mouse-wheel zoom follows the legacy frame-scoped behavior more closely now. The router marks the global wheel pulse even when the wheel key has no GTA_CONTROL binding, matching the Core-level `m_bMouseWheel` flag. Every zoom-in/out key event before the next successful pad composition is recorded as transient, omitted from the pad aggregate, and cleared immediately after that composition. A normal zoom key remains held until key-up. The key-event policy permits this event; the input controller derives whether the target control is zoom-in/out, instead of trusting an external caller-provided zoom flag.


### Input event router integration contract

The guarded `CKeyBinds` integration now uses the adapter as follows:

1. `CKeyBinds::RegisterModernControlBind` converts each live `CGTAControlBind*` to an adapter identity, a nonzero generated 32-bit ID, and a stable key-table index. The object pointer remains process-local and never crosses the game-module ABI.
2. `AddGTAControl` registers new binds; `RemoveGTAControl`, `RemoveAllGTAControls`, `Remove`, `RemoveDeletedBinds`, and `ClearCommandsAndControls` unregister them before the underlying objects are released or marked for deferred deletion.
3. `ProcessKeyStroke` evaluates the existing `TriggerKeyStrokeHandler` once, builds the modern policy context from menu/console/chat/GUI and cursor state, and routes the physical key event after the legacy `CallGTAControlBind` loop. This ordering preserves existing control-function callbacks while the modern router builds the pad state.
4. `CallGTAControlBind` mirrors programmatic bind-state changes into the modern tracker. The `m_bMouseWheel` flag is sent on every key event, including an unbound wheel event, so the one-frame zoom suppression remains global.
5. `SetControlEnabled` and `SetAllControlsEnabled` mirror gameplay-control enable flags. Adapter attachment also snapshots the current 44 control-enable values.
6. `OnLoseFocus` still sends ordinary key-up events first, then performs a final modern held-state reset.
7. The x64 Core Premake configuration defines `MTA_SAMODERN_CORE_INPUT`, so these hooks are selected when the x64 Core target is eventually enabled.

The source hooks and ownership path are now present: the modern Core runtime binds the already-started module, registers the controller callback, and attaches the adapter to CKeyBinds; shutdown detaches binds and unregisters the callback before releasing the Core-owned DLL reference. These are guarded source changes and the Core project still excludes non-x86 architectures, so they have not yet been validated in a complete x64 Core build.


### Control-domain transitions

A direct comparison with `CKeyBinds::DoPostFramePulse` confirmed that the legacy path releases all `CONTROL_FOOT` binds when the local player enters a vehicle, and all `CONTROL_VEHICLE` binds when the player exits. The modern input controller now mirrors that transition:

- Foot controls are reset on vehicle entry.
- Vehicle controls are reset on vehicle exit.
- The two `CONTROL_BOTH` actions (enter/exit and change camera) are preserved across the transition.
- The mode transition is evaluated only with gameplay active and a valid local-player snapshot. A frontend/menu frame or missing player does not consume the transition.
- The composer keeps its existing opposite-direction history; only the affected logical binds are released.

### Core bind identity adapter

`MtaSaModernCoreKeyBindAdapter` now provides the remaining lifetime seam for the eventual `CKeyBinds` hook:

- It accepts a live bind object's address as an in-process identity token and assigns a generated nonzero 32-bit binding ID.
- The object address is never passed through the game-module ABI. Only the generated numeric ID is stored by the input tracker.
- It stores each bind's stable key token, control index, GUI-ignore property and active state through the wrapped router.
- It supports registration, unregistration, active-state changes, ID lookup, key-event fan-out, focus-loss reset, global deactivation, and clear.
- Binding IDs are allocated with wraparound and collision checks; the adapter has the same fixed 256-entry capacity as the router.
- The Core caller must unregister before deleting a `CGTAControlBind`. Bulk/resource cleanup must unregister each affected bind or clear the adapter before releasing the corresponding objects.

The adapter means the Core no longer needs to invent or truncate object pointers into IDs. CKeyBinds::AddGTAControl, RemoveGTAControl, RemoveAllGTAControls, Remove, ClearCommandsAndControls, ProcessKeyStroke, CallGTAControlBind, control enablement and OnLoseFocus now register, release or update those IDs. This guarded path is owned by MtaSaModernCoreInputRuntime; it is source-integrated but awaits a full x64 Core build.


### Modern pad previous-state ownership

Under `MTA_SAMODERN_CORE_INPUT`, `CKeyBinds::DoPreFramePulse` no longer reads and copies the retail `CGame` pad state. The modern `MtaSaModernInputBridge` obtains the host's freshly sampled controller snapshot and calls `SetLocalPadPreviousState` immediately before invoking the MTA composition callback. This preserves the legacy previous-state timing without dereferencing the retail pad from the x64 path. The original pad-copy code remains unchanged for x86.

### Explicit Core input runtime owner

`Client/core/MtaSaModernCoreInputRuntime.h` now provides the Core-side ownership object for the completed input chain:

- It borrows an already-loaded module handle and binds the versioned module API with the required lifecycle/frame/local-player/local-pad/controller-configuration/game-state capabilities.
- It does not call `Start` or `Stop`: the host process owns the session lifecycle. The loader that supplied the handle must keep the DLL loaded until `Shutdown` succeeds.
- It creates and registers `MtaSaModernInputController`, then attaches `MtaSaModernCoreKeyBindAdapter` to the supplied `CKeyBinds` instance.
- It exposes an explicit gameplay-active update sourced from the host game-state query. Host READY/RUNNING alone is not treated as gameplay; frontend, pause menu, cutscene and pause state gate input composition.
- Shutdown detaches the key-bind adapter before unregistering the pad callback. If callback removal fails, it reports failure and keeps the controller/client state alive so the owner can retry; the object and module must not be destroyed/unloaded in that state.

The runtime is now owned by a guarded `CCore::m_pModernInputRuntime` pointer, with `AttachModernInputRuntime`, `SetModernGameplayActive`, and `ShutdownModernInputRuntime` entry points. `CCore::~CCore` attempts shutdown before destroying game subsystems. If callback removal fails, it deliberately retains the runtime object until process exit rather than freeing memory still referenced by the host callback; the runtime has already detached CKeyBinds and disabled gameplay composition.

The modern Core now acquires its own reference to the `game_sa_modern` DLL using the bootstrap-provided `MTA_SAMODERN_MODULE` path, verifies host and game-state readiness, and owns the input runtime/callback attachment lifetime. The module attach retry runs before frontend startup gating so a late host-ready transition does not skip the Core's first-menu/network initialization frame. It deliberately does not borrow the legacy `m_GameModule` handle, which still loads retail `game_sa`. Remaining work is the larger x64 Core migration: replace legacy `CGame`-dependent startup/teardown, game-settings, menu, rendering, model/area, and multiplayer call sites with modern services before removing the architecture exclusion. The current attachment code is therefore an implemented integration seam, not a claim that the full Core is x64-buildable or playable.


### Fixed-server client mode

The client now has one centralized endpoint policy in `Client/core/MtaFixedServerConfig.h`:

- `MtaFixedServer::kServerIp` is the only permitted literal IPv4 address. It is currently set to `127.0.0.1` (localhost) for local testing.
- `MtaFixedServer::kServerPort` is currently the standard MTA game port, `22003`.
- The sentinel is rejected, and the connection manager refuses every address/port other than the configured pair.
- The check is enforced at the lowest common `CConnectManager::Connect` entry point, so console `connect`, command-line `mtasa://` URIs, and the legacy server-browser connect callback cannot connect to another target.
- `CConnectManager::Reconnect` ignores stale saved host/port values and schedules reconnect only for the configured endpoint. It reuses a saved password only when the saved host and port already match that endpoint.
- The main menu no longer creates the Browse Servers item. Both mouse buttons on Quick Connect perform the same fixed-endpoint reconnect action.
- `CMainMenu::OnBrowseServersButtonClick` is disabled, and `CServerBrowser::SetVisible(true)` is rejected. The legacy data object remains alive only for password/history compatibility used by other connection code; its UI and list refresh path are not exposed.

For a different server later, change `kServerIp` and, when needed, `kServerPort` in `MtaFixedServerConfig.h`. The current endpoint is `127.0.0.1:22003`; the client accepts only that exact IPv4/port pair.


The final fixed-server pass also blocks bad targets before destructive reconnect side effects:

- Console `connect` validates the endpoint before `CModManager::Unload`, so a rejected address does not unload the current mod/session. Hostnames and DNS aliases are rejected; the configured target must be a literal IPv4 address.
- `reconnect` no longer reads a stale saved host/port as its target; it asks the connection manager to reconnect with no explicit address, and the manager pins that request to the configured endpoint.
- URI parsing and the console command's omitted-port default both use `MtaFixedServer::kServerPort`, so changing the configured port does not leave a second hard-coded 22003 default behind.
- The server-browser `Update` callback now only flushes deferred local configuration writes. It does not pulse lists, start pending refreshes, poll masters, rebuild filters or update list rows.
- The legacy browser's address-history quick-connect helper is now inert as well.

The fixed endpoint policy header and its unit test were compiled and executed in isolation with GCC in C++17 mode, both with the default unconfigured sentinel and with a sample configured IPv4. This verifies the endpoint parser/policy helper only; it is not a full MTA Core build or Windows CI run.


### Frame-scoped wheel pulse cleanup outside gameplay

The modern input controller now consumes the transient mouse-wheel marker on every host pad callback, even when the Core is in the frontend or the local-player query reports no player. It also clears the marker on an API/context failure or a failed composition attempt. This prevents a scroll event in the menu/loading state from carrying into gameplay and suppressing a later ordinary zoom-key event. The end-to-end controller test covers an unbound wheel event while gameplay is inactive, followed by a normal zoom press after gameplay resumes.


## Controller configuration and live Core input update

The host ABI now advertises MTA_SAMODERN_CAP_CONTROLLER_CONFIG and provides a game-thread-only get_controller_key(action, controller_type, key_out) query backed by ControlsManager. The module and Core runtime both require this capability, so older hosts fail closed. MTA stages all supported action mappings for keyboard, optional key, mouse and joystick before adding default GTA-control binds. The MTA action enum aligns with the host's enum except SPECIAL_CONTROL_DOWN and SPECIAL_CONTROL_UP; those two are explicitly swapped (host action 40 is turret up and 41 is turret down).

The module ABI appends the getter after the callback slot, and the host/MTA API tables now agree on the ordering of local-pad previous-state and horn-history slots. Tests cover capability validation, missing entry-point rejection, module/client forwarding, argument errors, C header compatibility and the legacy module table prefix.

The modern CKeyBinds source hooks are now connected to the adapter: bind object lifetimes, key-down/up fan-out, GUI-ignore metadata, key-stroke veto, programmatic pressed-state updates, control enablement, focus loss and mouse-wheel transient handling are forwarded through the Core-owned runtime. The modern DoPostFramePulse path no longer touches retail ped/task/pad objects. This remains source-level integration behind MTA_SAMODERN_CORE_INPUT; legacy game-settings, menu, startup/teardown, rendering and multiplayer call sites remain, so the x64 Core build exclusion is intentionally retained.


## Host game-state capability

The host API exposes MTA_SAMODERN_CAP_GAME_STATE and get_game_state(). On the game thread it reports main frontend, menu-open, local-player-present, gameplay-active, cutscene and paused flags using the host's actual menu manager, cutscene manager, timer and local-player snapshot. The module client validates and forwards this query; Core requires it before registering the modern pad callback. CCore uses it for the gameplay input gate, frontend initialization, and chat-input eligibility instead of reading the legacy CGame system state on the modern path. The current capability is part of host ABI v2 and the MTA client/module tests cover forwarding, null arguments and not-ready behavior.
## Modern Core model-cache safety boundary (2026-12-29)

The legacy CModelCacheManager is not a valid x64 implementation: its budget calculation reads the retail 32-bit address 0x08A5A80, its refcount decisions require CModelInfo, and its eviction policy reads streaming flags, loaded ped/vehicle group counts, model types and the current world area. A modern model-reference lease does not expose those facts.

The guarded modern path therefore:
- replaces the 194-entry upgrade preload with host-owned model-reference leases for the configured safe range; already-acquired leases are deduplicated and transient NOT_READY/OOM failures are retried on a later pulse;
- releases the matching lease when a model is restreamed, and the Core runtime releases every remaining lease after its input callback has been removed and before the module reference is dropped;
- does not read the retail streaming-memory address or run the legacy ped/vehicle cache-eviction algorithm, because streaming flags, loaded group counts, model types and current area are not yet exposed;
- does not mutate legacy CModelInfo refcounts; it uses only the versioned host model-reference API;
- still requests client-side restreaming when asked, but reports UnloadModel as unsuccessful because the host ABI does not expose a force-unload operation.

This is an intentional partial integration, not a replacement model manager. Resource custom-model loading, restreaming, TXD ownership and metadata-aware eviction must be migrated together before the Core x64 architecture exclusion can be removed.
## Modern disconnect/reset boundary (2026-12-29)

The legacy CModManager::TryStop path called CGameSA::Reset, which is not a single pause toggle. It restores camera fade, fire state, HUD visibility, vehicle/model properties, TXD overrides, world/building pools and the dynamic IPL world. The modern host ABI does not currently provide that complete operation, and its general restart APIs are not equivalent to this MTA-specific disconnect reset.

The modern Core therefore does not call the legacy CGameSA::Reset implementation. It only requests SetWorldPaused(false) through the host before resetting the multiplayer and network modules. This prevents a stale pause after disconnect, but it is not a complete world restore. A dedicated host reset-for-disconnect API must be implemented and tested before disconnect/reconnect can be considered feature-complete.
## Modern MTA overlay input gating (2026-12-29)

The host GAMEPLAY_ACTIVE flag covers the retail GTA frontend/menu/pause/cutscene state, but it does not know about MTA-owned CEGUI overlays. CCore now combines the host flag with MTA main-menu, console and chat-input ownership before enabling the modern pad callback.

The main menu exposes IsGameplayInputBlocked separately from IsVisible. The former remains true for FADE_IN, FADE_VISIBLE and FADE_OUT, and becomes false only at FADE_INVISIBLE. This avoids re-enabling gameplay input during either side of the fade transition while preserving the original IsVisible semantics.

The modern main-menu path no longer calls MultiplayerSA::DisablePadHandler, which patches a fixed retail GTA code address. Initial Core settings application and disconnect cleanup also avoid MultiplayerSA heat-haze/fast-clothes/tyre-smoke patching and MultiplayerSA::Reset until those operations have safe host-side equivalents.
## Additional modern Core safety isolation (2026-12-29)

- CMouseControl no longer compiles the legacy CPad ApplyAxes entry point in the modern path. The optional legacy fly/steer-with-mouse feature returns without touching CGame, CPed, CModelInfo or CGameSettings until the host exposes vehicle model class and mouse sensitivity metadata.
- CMessageLoopHook uses host FRONTEND/GAMEPLAY_ACTIVE state for Ctrl+Tab, Ctrl+1-9, F8 and client-message dispatch. Its CGame/SystemState checks remain only in the x86 branch.
- CMemStats retains process Working Set and system virtual-memory measurements but does not read retail streaming addresses, CStreamingInfo layout, CPools, MultiplayerSA statistics or D3D9-only data on the modern path. Its legacy D3D9 overlay is disabled until a host renderer statistics API exists.
- The modern main menu and Core settings path avoid MultiplayerSA's fixed-address pad handler, heat-haze, fast-clothes and tyre-smoke patches, and the mod stop path avoids MultiplayerSA::Reset.


## Settings/controller dependency inventory (2026-12-29)

A source-level inventory was extracted from the current `Client/core/CSettings.cpp` rather than inferring a generic settings ABI. The following distinct member calls are made through legacy settings/controller objects:

- `gameSettings`: `GetRadioVolume()` (line 460), `GetSFXVolume()` (line 474), `IsRadioEqualizerEnabled()` (line 2219), `IsRadioAutotuneEnabled()` (line 2220), `IsUsertrackAutoScan()` (line 2221), `GetUsertrackMode()` (line 2240), `IsMipMappingEnabled()` (line 2253), `GetDrawDistance()` (line 2261), `GetBrightness()` (line 2262), `GetFXQuality()` (line 2281), `GetAntiAliasing()` (line 2291), `GetNumVideoModes()` (line 2440), `GetVideoModeInfo()` (line 2444), `IsUnsafeResolution()` (line 2452), `UpdateFieldOfViewFromSettings()` (line 2770), `SetDrawDistance()` (line 2771), `SetBrightness()` (line 2772), `SetFXQuality()` (line 2773), `SetAntiAliasing()` (line 2774), `ResetVehiclesLODDistance()` (line 2775), `ResetPedsLODDistance()` (line 2776), `SetDynamicPedShadowsEnabled()` (line 2777), `SetRadioVolume()` (line 2855), `SetSFXVolume()` (line 2856), `Save()` (line 2857), `SetRadioAutotuneEnabled()` (line 2904), `SetRadioEqualizerEnabled()` (line 2905), `SetUsertrackAutoScan()` (line 2907), `SetUsertrackMode()` (line 2908), `SetMouseSensitivity()` (line 2948), `GetMouseSensitivity()` (line 2964), `SetMipMappingEnabled()` (line 4475), `SetAspectRatio()` (line 4512), `SetVolumetricShadowsEnabled()` (line 4517), `SetGrassEnabled()` (line 4577), `ResetBlurEnabled()` (line 4602), `ResetCoronaReflectionsEnabled()` (line 4607)
- `pController`: `SetVerticalAimSensitivity()` (line 2946), `GetVerticalAimSensitivityRawValue()` (line 2947), `SetMouseInverted()` (line 2951), `SetFlyWithMouse()` (line 2952), `SetSteerWithMouse()` (line 2953), `SetClassicControls()` (line 2954), `SetVerticalAimSensitivityRawValue()` (line 2955), `GetVerticalAimSensitivity()` (line 2965), `SetVerticalAimSensitivitySameAsHorizontal()` (line 4414)

Additional direct access sites in this file include the legacy settings/controller getters at lines . These are the remaining integration boundaries even though settings visibility/configuration code has already received modern-path guards and presentation work.

Do not create a broad host settings table from this inventory alone. Separate persistent MTA/client configuration (already owned by CVARS/application settings) from GTA runtime settings, renderer/display preferences, audio levels, and controller bindings. The controller mapping query is already available through the modern controller-config capability; it should be reused rather than duplicated. The next implementation pass should classify each remaining call by ownership and side effects, then migrate only the settings actually required by the x64 startup/menu vertical slice. Preserve the x86 implementation unchanged.


### Settings audit: modern-path guard coverage

The follow-up preprocessor-aware scan of `Client/core/CSettings.cpp` found that only the radio/SFX volume reads and writes plus the legacy `CGameSettings::Save()` call in the audio-volume handler are currently under the `MTA_SAMODERN_CORE_INPUT` split. The remaining direct settings/controller calls are unconditional in the source, including video-mode enumeration/selection, graphics quality and distance, aspect ratio, shadows/grass, radio/usertrack options, mouse sensitivity, and controller preference setters/getters. Consequently, the current source must not be interpreted as having a modern settings implementation merely because settings visibility and some configuration paths were patched earlier. The x64 Core build exclusion still prevents these paths from becoming a supported x64 build.

The immediate safe implementation boundary is to keep UI-owned values in CVARS/application settings where that is already the source of truth, and avoid constructing or dereferencing `CGameSettings*` / `CControllerConfigManager*` on the modern backend. Video-mode enumeration and renderer options require a renderer-owned display/configuration contract; GTA audio/radio/usertrack controls require host capabilities or explicit unsupported UI state; controller preferences should be split between already-supported effective key mappings and any not-yet-exposed mouse/aim settings. Do not blanket-wrap the unconditional calls with null checks: their surrounding handlers also mutate native game state and need a deliberate modern implementation or a disabled/unsupported state.


## Core factory and startup blocker audit (2026-12-29)

A direct inspection of the current Core source confirms that the modern input macro has not yet changed the game-module factory: `CCore::CreateGame()` still unconditionally calls `CreateModule<CGame>(..., "game_sa", "GetGameInterface", this)` and immediately queries `GetGameVersion()`. This is a hard x64 startup blocker, not a harmless unused fallback. The modern input runtime is attached separately in `DoPostFramePulse`, but it does not replace the legacy `m_pGame` module or its ownership.

Do not change this factory to leave `m_pGame == nullptr` as an isolated patch. The Core constructor/destructor, `ApplyGameSettings`, GUI initialization, menu/settings flows, version updater, model cache, multiplayer and dependent modules still contain legacy game assumptions. A null pointer would convert a visible architecture blocker into a runtime crash. The factory migration must be a coordinated startup-path change with explicit backend state and capability checks, and it must be paired with guards/migrations for every consumer reachable before the first gameplay frame.

### Required factory migration sequence

1. Introduce a Core-owned backend discriminator and a modern runtime owner whose lifetime is independent of the legacy `CModuleLoader m_GameModule`.
2. In modern builds, resolve the host module from the bootstrap-provided path, validate ABI version/table size/capabilities, and wait for host READY before exposing the modern backend as available. Never load `game_sa` on this path.
3. Keep the x86 factory and version check byte-for-byte behaviorally unchanged.
4. Move startup consumers off `GetGame()` in dependency order: settings application, version updater, menu/game state, GUI/render device initialization, model cache, multiplayer and teardown.
5. Make unavailable capabilities explicit and fail startup with a diagnostic rather than returning a fabricated `CGame*` or continuing with a partial null object.
6. Add a Windows x64 Core build job only after the remaining D3D9/RenderWare/legacy module dependencies are either isolated or replaced. The existing Premake `architecture:not x86` exclusion remains intentional until this gate is met.

### Startup-path acceptance checks

- Modern x64 startup never attempts to load `game_sa.dll` or resolve `GetGameInterface`.
- x86 startup still loads the original `game_sa` module and preserves its version rejection behavior.
- Missing host DLL, incompatible ABI, missing required capability, and host-not-ready are distinct logged outcomes.
- Core shutdown unregisters all host callbacks before releasing the module reference.
- A test exercises factory selection independently from the host engine and verifies that the modern branch cannot fall through to the legacy loader.
