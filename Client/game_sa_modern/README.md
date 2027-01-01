# Game SA Modern bootstrap module

This is the first loadable Windows x64 game-module boundary for the sa_modern host bridge.

The module exports `MtaSaModernGame_GetApi`, a versioned C ABI table for the future x64 Core loader. The table exposes only host-backed lifecycle, module-session and host-runtime state, frame, local-player, mutation, streaming, model-reference, local-pad, controller-configuration and frontend/game-state operations; callers must check its ABI version, structure size, capabilities, and result codes. Module-session state and host-runtime state are separate state machines. The original `MtaSaModernGame_Start` / `Stop` exports remain available for the standalone host bootstrap.

The public SDK includes `MtaSaModernGameModuleClient`, which validates the module table and can resolve it from an already loaded Windows DLL handle without taking ownership of that handle. Its CMake tests cover ABI rejection paths and the typed lifecycle/frame calls; the tests also cover pad callbacks, controller-configuration and game-state forwarding, and a separate C translation unit checks that the public module header remains C-compatible.

The module is intentionally a narrow bootstrap/runtime bridge, not a concrete MTA `CGame` implementation or a complete playable client. It exports a small C ABI for the future Core loader:

- `MtaSaModernGame_Start`: resolve `MTA_SaModern_GetApi` from the current process, validate lifecycle/frame capabilities and register the session callbacks.
- `MtaSaModernGame_Stop`: unregister host callbacks. Must run on the game thread before unloading this module.
- `MtaSaModernGame_GetState`: read the session state.
- `MtaSaModernGame_SetPaused`: forward the pause request to the host on the game thread.
- `MtaSaModernGame_GetFrameInfo`: read the current host frame snapshot.
- `get_controller_key`: read the host's effective keyboard, optional-key, mouse and joystick mapping for a GTA action.

The module is built only for Windows x64 and links the `game_sa_modern_bridge` SDK static library. The retail `Game SA` target remains x86-only.

## Current limitations

- The x64 Core attachment path polls `MTA_SAMODERN_MODULE` from the process environment once per second, loads a second reference to that DLL, and attaches its input observer only after the host runtime reports `READY` or `RUNNING`. The companion `sa_modern` host remains responsible for loading and starting the module; see [the host bootstrap instructions](https://github.com/Almamu/sa_modern/blob/dev/mta-x64-host-api/docs/MTA_X64_MODULE_BOOTSTRAP.md). The Core updates the input controller's gameplay gate from the Core game state and releases its DLL reference only after callback unregistration succeeds. Guarded CKeyBinds hooks now register live GTA-control binds, route key transitions and focus loss, and load default control mappings through the host's controller manager.
- It does not implement the 137-method MTA `CGame` interface.
- It does not create the full MTA local-player wrapper or enable gameplay/networking. Remote entity lifecycle, synchronization and MTA multiplayer integration remain unfinished.
- The owner must call Stop on the game thread before unloading. The session destructor intentionally fails fast if a live callback registration would otherwise outlive the module.

This target proves the next integration seam: a separately built x64 MTA game module can own the versioned host session without pulling retail x86 game-adapter code into the x64 build.

## MTA x64 loader integration

When launched through the x64 MTA Loader, the loader validates that the selected
host executable is 64-bit, verifies that `MTA/mta/game_sa_modern.dll` exists,
and sets `MTA_SAMODERN_MODULE` to that absolute path before creating the host
process. The host can therefore load and start the module before its first game
frame, and the same inherited environment value is available to the Core-side
attachment path. For manual host launches, set the variable as described above.

The bootstrap workflow builds this DLL as the `Game SA Modern` x64 target and
publishes it together with the x64 loader proxy. The module must be installed
at the path checked by the loader; the host executable is published separately
by the matching `sa_modern` build step.

The x64 `Client Core` target is enabled in the generated build graph
and is compiled by the bootstrap workflow. Its successful compilation and
runtime behavior still need CI verification. A separate launch blocker is the
network module: `utils/buildactions/install_data.lua` currently downloads
only the legacy `netc.dll` and does not configure an x64 build. The loader
checks that both `netc.dll` and `core.dll` are AMD64 before starting the
host, and refuses to launch if either has the wrong architecture. An x64
network module or a replacement network implementation is required before
connecting to a multiplayer server. See [the x64 network bridge design](../../docs/x64-network-bridge.md)
for the ABI inventory and the proposed 32-bit helper / 64-bit proxy boundary.

## CI smoke test

The Windows x64 ABI workflow configures this directory's CMake project, builds the real module DLL and runs the API-client, C-header and module-bootstrap smoke tests in Release mode. The module test intentionally runs without a host executable: it verifies the detached/error lifecycle and export boundary, not gameplay or a live MTA session.

Local equivalent on a Windows machine with CMake and Visual Studio installed:

```powershell
cmake -S Tests/game_sa_modern_abi -B build/sa-modern-abi -A x64
cmake --build build/sa-modern-abi --config Release
ctest --test-dir build/sa-modern-abi -C Release --output-on-failure
```
