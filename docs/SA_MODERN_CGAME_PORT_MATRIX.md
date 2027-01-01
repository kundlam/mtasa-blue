# sa_modern x64: CGame and ped adapter port matrix

This is a source-derived implementation inventory for the MTA x64 game adapter. It is a planning document, not a claim that the listed APIs are implemented.

## Interface size

- `CGame`: 137 pure virtual methods.
- The exact virtual inheritance chain is `CEntity → CPhysical → CPed → CPlayerPed`: `CEntity` adds 54 pure virtuals, `CPhysical` adds 31, `CPed` adds 80, and `CPlayerPed` adds 6. The complete player wrapper therefore has 171 inherited/declared pure-virtual slots to satisfy, not just the 6 declared directly on `CPlayerPed`.
- The retail `CGameSA`, `CPedSA` and related `*SAInterface` classes are tied to the 32-bit GTA executable and are not an x64 implementation.

## CGame virtual methods by subsystem

### Subsystem accessors (46)

`GetPools`, `GetPlayerInfo`, `GetProjectileInfo`, `GetRadar`, `GetClock`, `GetCheckpoints`, `GetCoronas`, `GetEventList`, `GetFireManager`, `GetExplosionManager`, `GetGarages`, `GetHud`, `GetWeather`, `GetWorld`, `GetCamera`, `GetPickups`, `Get3DMarkers`, `GetPad`, `GetAERadioTrackManager`, `GetAudioEngine`, `GetAEAudioHardware`, `GetAESoundManager`, `GetAudioContainer`, `GetStats`, `GetTasks`, `GetSettings`, `GetCarEnterExit`, `GetControllerConfigManager`, `GetRenderWare`, `GetHandlingManager`, `GetAnimManager`, `GetStreaming`, `GetVisibilityPlugins`, `GetKeyGen`, `GetRopes`, `GetFx`, `GetFxManager`, `GetWaterManager`, `GetWeaponStatManager`, `GetPointLights`, `GetCollisionStore`, `GetBuildingRemoval`, `GetRenderer`, `GetVehicleAudioSettingsManager`, `GetWeaponInfo`, `GetModelInfo`

### Game state and clocks (16)

`GetSystemTime`, `GetSystemFrameCounter`, `IsAtMenu`, `StartGame`, `SetSystemState`, `GetSystemState`, `Pause`, `SetTimeScale`, `GetFPS`, `GetTimeStep`, `GetOldTimeStep`, `GetTimeScale`, `Initialize`, `Reset`, `Terminate`, `InitLocalPlayer`

### World timing and player setup (8)

`GetGravity`, `SetGravity`, `GetGameSpeed`, `SetGameSpeed`, `GetMinuteDuration`, `SetMinuteDuration`, `GetBlurLevel`, `SetBlurLevel`

### Game options and behavior (32)

`GetGameVersion`, `IsCheatEnabled`, `SetCheatEnabled`, `ResetCheats`, `IsRandomFoliageEnabled`, `SetRandomFoliageEnabled`, `IsMoonEasterEggEnabled`, `SetMoonEasterEggEnabled`, `IsExtraAirResistanceEnabled`, `SetExtraAirResistanceEnabled`, `IsUnderWorldWarpEnabled`, `SetUnderWorldWarpEnabled`, `SetVehicleSunGlareEnabled`, `IsVehicleSunGlareEnabled`, `SetCoronaZTestEnabled`, `IsCoronaZTestEnabled`, `IsWaterCreaturesEnabled`, `SetWaterCreaturesEnabled`, `IsBurnFlippedCarsEnabled`, `SetBurnFlippedCarsEnabled`, `IsFireballDestructEnabled`, `SetFireballDestructEnabled`, `IsExtendedWaterCannonsEnabled`, `SetExtendedWaterCannonsEnabled`, `IsRoadSignsTextEnabled`, `SetRoadSignsTextEnabled`, `IsTunnelWeatherBlendEnabled`, `SetTunnelWeatherBlendEnabled`, `IsIgnoreFireStateEnabled`, `SetIgnoreFireStateEnabled`, `IsVehicleBurnExplosionsEnabled`, `SetVehicleBurnExplosionsEnabled`

### Weapon/render controls (4)

`CreateWeapon`, `CreateWeaponStat`, `SetWeaponRenderEnabled`, `IsWeaponRenderEnabled`

### Data validation and streaming (12)

`VerifySADataFileNames`, `PerformChecks`, `GetCheckStatus`, `SetAsyncLoadingFromScript`, `SuspendASyncLoading`, `IsASyncLoadingEnabled`, `FlushPendingRestreamIPL`, `ResetModelLodDistances`, `ResetModelFlags`, `ResetAlphaTransparencies`, `DisableVSync`, `ResetModelTimes`

### Ped context and gameplay hooks (7)

`OnPedContextChange`, `GetPedContext`, `GetShaderReplacementStats`, `SetPreWeaponFireHandler`, `SetPostWeaponFireHandler`, `SetTaskSimpleBeHitHandler`, `GetObjectGroupPhysicalProperties`

### File IDs and world lifecycle (12)

`GetBaseIDforDFF`, `GetBaseIDforTXD`, `GetBaseIDforCOL`, `GetBaseIDforIPL`, `GetBaseIDforDAT`, `GetBaseIDforIFP`, `GetBaseIDforRRR`, `GetBaseIDforSCM`, `GetCountOfAllFileIDs`, `RemoveGameWorld`, `RestoreGameWorld`, `SetBuildingPoolSize`

## Adapter staging

The actual deathmatch constructor call sequence and its 57 Multiplayer / 14 GUI input dependencies are recorded in [the deathmatch bootstrap audit](SA_MODERN_DEATHMATCH_BOOTSTRAP.md). The Core platform/renderer teardown blockers are recorded in [the Core embedding audit](SA_MODERN_CORE_EMBEDDING.md).

### Stage A — loadable game module and Core session

- Export the factory expected by `CCore::CreateGame`, construct a concrete x64 `CGame` adapter and connect it to `MtaSaModernGameSession`.
- Implement `Initialize`, `Reset`, `Terminate`, `StartGame`, `GetSystemState`, `SetSystemState`, `Pause`, `SetTimeScale`, frame/time queries and `GetGameVersion` against the host lifecycle/frame API.
- Return no success-shaped values for engine subsystems that have not been implemented. Core startup dependencies must be identified from the actual call path before the adapter starts a mod or deathmatch module.

### Stage B — local player and core world access

- Implement the `CGame` accessors required for pools, world, camera, pad, model info, streaming and RenderWare integration using sa_modern-backed wrappers; keep unavailable subsystems disabled.
- Implement a concrete `CPlayerPed`/`CPed`/`CPhysical`/`CEntity` wrapper backed by `MtaSaModernEntityHandle`, and preserve the retail ownership rule: wrap the existing engine-owned player; do not spawn a parallel local ped.
- Wire `_CreateLocalModel` and `_DestroyLocalModel` to the lease-backed model request/reference/assignment API. Keep the assigned lease alive; release it only after another skin assignment succeeds or the MTA player detaches. Vehicle occupants remain unsupported until seat/occupant relinking exists.

### Stage C — gameplay and multiplayer

- Add task manager, weapon inventory, weapon fire, clothes, animation and player state operations required by `CClientPed`.
- Add seat/occupant relinking and vehicle entity operations.
- Add remote ped/vehicle/object handles, streaming policy, network synchronization and resource/custom archive support. Only enable MTA subsystems after every dependency they call is implemented.

## Grounded source map

- `Client/sdk/game/CGame.h`: the 137-method engine contract.
- `Client/sdk/game/CEntity.h`, `CPhysical.h`, `CPed.h`, `CPlayerPed.h`: the full ped inheritance chain and method requirements.
- `Client/game_sa/CGameSA.cpp`: retail x86 lifecycle and local-player integration reference only.
- `Client/game_sa/CPoolsSA.cpp`, `CPlayerPedSA.cpp`: native-ped wrapping and ownership semantics reference only.
- `Client/mods/deathmatch/logic/CClientPed.cpp`: actual local-model create/destroy, task, weapon and clothing call sites.

**Current state:** the companion sa_modern host has lifecycle/frame, local-player read/mutate, DFF streaming, model-reference leases and native local-player ped-model assignment. The MTA SDK now has the typed wrapper and session bootstrap. No concrete `CGame` or `CPlayerPed` adapter consumes them yet; no playable x64 MTA client exists.
