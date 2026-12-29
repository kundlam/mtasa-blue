# sa_modern x64: MTA Core embedding audit

This document records the current MTA Core entry point and the work required before embedding it into the sa_modern process. It is a source audit and implementation plan, not an embedded Core implementation.

## Current Core DLL entry point

The current `Client/core/Core.cpp` exports only:

- `SetMTADirectory(path, length)`
- `SetGTADirectory(path, length)`
- `InitializeCore()`

`InitializeCore()` returns early if a Core singleton already exists, if `IsGTAProcess()` is false, or if either install directory has not been supplied. It then sets the process AppUserModelID, installs the memory-allocation failure handler and constructs `new CCore()`.

There is no public `ShutdownCore()` or explicit host-owned teardown export. In `DllMain(PROCESS_DETACH)`, the current code removes UTF-8 file hooks and, when `IsGTAProcess()` is true, calls `ExitProcess(0)`. The apparent deletion of `g_pCore` after that call is unreachable. This is not a suitable explicit lifecycle for a DLL embedded inside another engine process.

## Why calling InitializeCore() is not safe yet

### CCore construction side effects

The current `CCore::CCore()` constructs settings/XML, localization, console logging, commands and connect management. It then constructs `CLocalGUI`, `CGraphics` and `CModManager`, installs crash handlers, creates Direct3D data, keybind/mouse objects and the retail hook managers. It calls `ApplyHooks()` unconditionally before constructing the FPS limiter, tray, Steam client and Discord presence.

`CCore::ApplyHooks()` currently:

- installs the DirectInput hook;
- installs the SetCursorPos hook;
- detours `kernel32!LoadLibraryA` to skip the obsolete DirectPlay dependency.

`ApplyHooks2()` later installs the Direct3D hook manager, while `ApplyHooks3()` uses the retail `CDirect3DHook9` device hook. Skipping only one call is therefore not a sufficient renderer/input separation.

### D3D9-specific graphics and GUI

The MTA `CGraphics` implementation is not renderer-neutral. Its device lifecycle receives `IDirect3DDevice9*`, creates D3D9 fonts/sprites/render-item resources, saves D3D9 state blocks and back-buffer resources, and uses the D3D9 screen-grabber and pixel manager.

The GUI initialization contract is also D3D9-based: `CCore::InitGUI(IDirect3DDevice9*)` and `CreateGUI()` build the existing CEGUI layer. The current `CLocalGUI` and its chat, console, menu and debug view are coupled to that GUI. sa_modern can run D3D9, OpenGL or Vulkan, so an MTA overlay cannot assume that a D3D9 device exists or owns the render pass.

The `CCore` destructor assumes the GUI was fully constructed: it accesses the main-menu settings window to restore GTA volume and later calls `m_pGUI->ClearInputHandlers(INPUT_CORE)`. A bootstrap that skips GUI initialization without also refactoring cleanup will dereference uninitialized/null GUI state.

### CModManager and frame execution assumptions

The current `CModManager` assumes the retail Core services are alive:

- `DoPulsePreFrame()` unconditionally calls `GetFPSLimiter()->OnFrameStart()`.
- `DoPulsePostFrame()` calls the network pulse when no client module is loaded, and always calls the Core reliable pulse.
- `Start()` and `Stop()` use `CMessageLoopHook::SetRefreshMsgQueueEnabled()`.
- `TryStart()` loads the fixed `mods/deathmatch/client.dll` path and calls `InitClient()` followed by `ClientInitialize(..., CCore*)`.
- After initialization it accesses the local GUI console and chat. Shutdown accesses the graphics screen-grabber, GUI cursor and main menu, and resets the Game, Multiplayer and Network adapters.

The current FPS limiter is another Core-owned clock/throttle. If sa_modern owns the game frame cadence, the MTA client must not add a second independent limiter. The Core needs an injected host frame-pacing contract or a deliberate no-op limiter that still satisfies the existing interface.

The deathmatch client has a separate, large constructor-time dependency set: CClientGame registers 57 Multiplayer callbacks/options, 5 Game/audio hooks, 14 GUI input/focus/window handlers, 3 Core keybind handlers and one network packet handler before it sends its join-data packet. This inventory is documented in docs/SA_MODERN_DEATHMATCH_BOOTSTRAP.md. A basic CGame lifecycle adapter is not enough to load CClientGame; the modern CMultiplayer, GUI/input and network contracts must also be present or explicitly deferred.

### Retail game modules are not the modern engine

`CCore::CreateGame()` currently loads `game_sa.dll` and resolves `GetGameInterface`. `CreateMultiplayer()` loads `multiplayer_sa.dll` and calls the retail Multiplayer interface initialization. Those modules are x86-only and depend on GTA SA fixed addresses.

The modern process needs separate module names and factories, initially `game_sa_modern.dll` and later `multiplayer_sa_modern.dll`. The current MTA branch has a typed sa_modern host consumer and a process-level `MtaSaModernGameSession`, but no concrete `CGame` or `CPlayerPed/CPed` adapter yet. The session alone does not satisfy the Core module interfaces.

## Required refactor before Core can be embedded

### 1. Give Core an explicit host mode and owned lifecycle

Add an explicit host configuration before constructing `CCore`; do not infer modern mode from the executable name or a D3D device. The modern host must be able to:

- initialize the Core once with explicit MTA and game-data paths;
- supply the modern engine's host/session interface;
- pulse Core pre-frame, post-frame and pre-HUD/render work from sa_modern's main thread;
- shut Core down explicitly before unloading the Core DLL;
- detach all callbacks and release model leases before the host engine destroys its objects.

Add an explicit teardown API and make construction rollback/destruction safe when only a subset of optional services has been initialized. Remove the current process-exit behavior from any new explicit embedded teardown path; normal retail behavior must remain unchanged.

### 2. Split Core foundation from platform/runtime services

Separate the existing monolithic construction into stages:

- Core foundation: paths, XML/settings, localization, logger, commands, keybind data and server cache.
- Platform services: Win32 window/message-loop/input hooks, DirectInput, cursor hooks, D3D9 data and tray integration.
- Renderer/UI services: graphics abstraction, GUI, chat, menu, debug view and CEGUI.
- Game/network services: network, Game adapter, Multiplayer adapter, XML client modules and deathmatch client.

The modern host should be able to construct only the stages it supports. Any method returning a disabled service must fail explicitly or return a documented unavailable result; it must not return success-shaped null-dependent behavior.

### 3. Replace renderer, input and frame-pacing assumptions

Introduce host interfaces for:

- render callback registration and a renderer-neutral overlay command/texture contract;
- keyboard, mouse, cursor and focus/input forwarding from sa_modern;
- frame timing and frame pacing, with MTA's FPS limiter disabled/delegated when the engine owns the cadence;
- window/viewport and resolution information without a D3D9 device pointer.

The first renderer integration should use one verified sa_modern render seam shared by D3D9, OpenGL and Vulkan. It must not call the existing `CGraphics::OnDeviceCreate(IDirect3DDevice9*)` without a real D3D9 device.

### 4. Add modern module factories before starting deathmatch

Implement a concrete x64 `CGame` factory that resolves the host ABI and provides the initial lifecycle/time/pause subset. Then add the local-player `CPlayerPed/CPed` wrapper and connect `CClientPed::_CreateLocalModel/_DestroyLocalModel` to the lease-backed model assignment API. Only after these operations and their required task/weapon/clothes/animation dependencies exist should Core load the deathmatch `client.dll`.

The retail x86 `game_sa.dll` / `multiplayer_sa.dll` loader path and its absolute-address hook code must remain isolated from the modern path.

## Safe sequence

1. Keep the existing retail `InitializeCore()` path and upstream MTA behavior unchanged.
2. Add and test a separate modern Core host configuration plus explicit initialize/teardown API, initially without creating the deathmatch client.
3. Split/guard D3D9 hooks, message-loop hooks, GUI and FPS limiter assumptions.
4. Integrate the modern render/input/frame host interfaces.
5. Load the new x64 `game_sa_modern` module and implement the lifecycle subset of `CGame`.
6. Add the modern player adapter and only then enable MTA Core's deathmatch client.

**Current status:** the sa_modern host ABI, local-player model/lease functions and MTA-side session bootstrap are implemented in source. The Core embedding refactor described above is not implemented. Calling the existing `InitializeCore()` in sa_modern would still enter the retail CCore constructor and install the old hooks; do not use it as the modern bootstrap.
