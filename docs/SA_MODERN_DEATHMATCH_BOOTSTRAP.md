# sa_modern x64: deathmatch startup and first local-player call path

This is a source-derived call-path audit for the first MTA Core/game adapter milestones. It records what the current deathmatch client actually calls; it does not claim that these call sites have been ported.

## 1. Core loads and initializes the deathmatch client module

The retail MTA flow in CCore::CreateModManager()/CModManager::TryStart() loads the deathmatch module from the configured mod path, resolves its InitClient export, obtains the CClientBase instance and calls ClientInitialize(arguments, CCore*).

In Client/mods/deathmatch/Client.cpp, InitClient() allocates the CClient singleton. CClient::ClientInitialize() then:

1. checks pCore->GetVersion() == MTACORE_20;
2. stores CCoreInterface* and obtains GetLocalization(), GetGame(), GetMultiplayer() and GetNetwork();
3. modifies Core state with SetOfflineMod(false) and SetChatVisible(true, false);
4. registers commands and keybind control functions;
5. creates CClientGame and starts the join flow through StartGame(nickname, password).

The first hard requirement is therefore not a fully playable game interface in isolation: the deathmatch module requires a coherent CCoreInterface service set plus valid CGame, CMultiplayer and CNet implementations before it can even construct the client game.

## 2. CClientGame construction uses Core GUI and Multiplayer immediately

The current CClientGame::CClientGame() does substantially more than store connection parameters:

- calls CStaticFunctionDefinitions::PreInitialize(g_pCore, g_pGame, this, &m_Events);
- constructs the packet handler and client managers;
- reads the Core focus state;
- configures multiplayer glitch/vision flags through g_pMultiplayer;
- configures mod/resource/cache directories;
- registers key, mouse, focus, moved and sized input callbacks through g_pCore->GetGUI();
- creates the root entity, model cache, debug hook manager and moving-object manager;
- constructs camera, player/ped/vehicle/object/weapon managers, model manager, Lua/resource managers, network RPC/sync managers, etc.

A session bootstrap by itself does not satisfy this contract. The first embedded-Core milestone needs either the existing GUI/input service contracts backed by sa_modern, or a staged client bootstrap that deliberately defers GUI-dependent code until the renderer-neutral UI host is available. Returning a null GUI and then calling CClientGame unchanged will fail during construction.

## 2/A. Constructor-time engine hook contract

A source count of the current CClientGame constructor shows why the first CMultiplayer adapter cannot be a thin marker interface:

- 57 calls to g_pMultiplayer in the constructor, covering glitch flags and callback registration for weapon fire, bullets, explosions, damage/death/fire, projectiles, world/render phases, animation, collision, vehicle damage, destruction and ped stepping;
- 5 calls to g_pGame, including pre/post weapon-fire, task-hit and audio-world-sound hooks, plus async script-loading configuration;
- 14 GUI input/resize/focus handler registrations;
- 3 Core keybind handler registrations and one network packet-handler registration.

The rest of CClientGame.cpp is broader still (source count: 153 g_pMultiplayer calls, 187 g_pGame calls, 19 GUI accessor calls and 64 network accessor calls across the full file). Therefore Core cannot safely load the deathmatch module just because a basic CGame lifecycle adapter exists.

The first x64 CMultiplayer implementation must either provide real equivalents for the constructor-time callbacks or explicitly gate/defer CClientGame construction. Render-related callbacks must not be registered to a host API that does not invoke them; the current session rejects on_before_render until a renderer-neutral seam exists.

## 3. StartGame sends join data; it does not create the local player immediately

CClientGame::StartGame(nickname, password) validates/stores the nickname, checks g_pNet->IsConnected(), displays a Core message box, allocates a network bitstream and sends PACKET_ID_PLAYER_JOINDATA with MTA/netcode/bitstream versions, client version, game version, nickname and password hash.

The connection and server-side join flow continues asynchronously through Core/Net pulses and packet handlers. The local player is not created by the initial call to StartGame().

## 4. In-game transition constructs the local CClientPlayer

The current CClientGame::Event_OnIngame() prepares the single-player world for MTA:

- unpauses the game;
- changes HUD components;
- disables gang tags and resets building removals/world occlusions;
- resets model LOD distances, model flags, alpha transparency and model times;
- enables weapon rendering and opens the game areas;
- resets wanted level, map state, water state and camera clipping;
- removes custom models from the model manager;
- constructs new CClientPlayer(m_pManager, m_LocalID, true), parents it to the root, sets nickname, freezes it at a safe position, restores stats and configures player fatigue behavior.

The CClientGame::DoPulse() path later calls g_pGame->Initialize() once the manager reports the game loaded and Core reports the connection established. This initialization ordering matters: the new x64 game adapter must report engine readiness and world state in the order expected by the client transition, not merely when the process starts.

## 5. CClientPlayer → CClientPed → existing native player ped

CClientPlayer derives from CClientPed. Its local-player constructor marks it as the PlayerManager's local player and initializes local voice state.

The base CClientPed::Init(..., bIsLocalPlayer=true) then:

1. initializes the entity-reference manager and model/pad fields;
2. obtains local multiplayer shot-sync storage;
3. calls _CreateLocalModel();
4. initializes analog pad state;
5. sets health, armour and removes weapons;
6. places the player at the initial position.

CClientPed::_CreateLocalModel() is the critical engine boundary:

1. calls g_pGame->InitLocalPlayer(this);
2. obtains the existing player ped from g_pGame->GetPools()->GetPedFromRef(1) and requires it to be a CPlayerPed;
3. obtains the native ped task manager and stores the CClientPed* pointer through the engine wrapper;
4. requests a model reference for m_pModelInfo using blocking ModelAddRef;
5. verifies that the model RW object exists;
6. changes the existing native player ped's model through SetModelIndex if needed;
7. applies landing/fighting-style/movement/jetpack state, rebuilds clothes, restores entity tracking and notifies the streamer.

This confirms the essential ownership rule: MTA adopts and wraps the game's already-existing player ped. It must not create a second local ped in the modern engine.

## 6. Detach and model-change lifecycle

CClientPed::_DestroyLocalModel():

- removes the player from a vehicle through the internal vehicle path if needed;
- invalidates the MTA client-entity mapping and the local-player pool association;
- flushes tasks before clump/model changes;
- restores the default model when available;
- releases the MTA model reference;
- clears its wrapper/task-manager pointers without deleting the engine-owned local player.

CClientPed::_ChangeModel() is also reference-sensitive: it remembers the previously loaded model, acquires a reference to the new model, changes the ped model, rebuilds clothes and only then releases the old reference. The modern adapter must preserve this ordering with model lease tokens. A lease currently bound to the player's model returns IN_USE; the MTA side should acquire the new lease, assign the new model, switch its active lease, then release the old lease.

## 7. First x64 implementation sequence

### Gate A — Core foundations before deathmatch module load

- Explicit modern Core init/shutdown and safe partial-construction rollback.
- Core service contracts for paths, localization, commands, keybinds, GUI/input, network, Game and Multiplayer.
- Keep existing retail D3D9/window/message-loop hooks out of the sa_modern process.
- Renderer-neutral frame pacing and event forwarding from sa_modern.

### Gate B — loadable modern game module

- Add game_sa_modern.dll with the factory expected by the Core module loader.
- Its CGame implementation owns a MtaSaModernGameSession and starts/stops it on the engine/game thread.
- Implement only lifecycle, timing, pause and the first engine-state methods needed for Core/client startup. All other methods must be explicitly unavailable, not fake successful no-ops.
- Create the modern CMultiplayer boundary only after the MTA Core/client startup path proves which operations it needs.

### Gate C — local player wrapper

- Implement CEntity → CPhysical → CPed → CPlayerPed as a handle-backed adapter (171 pure-virtual slots in the current SDK).
- InitLocalPlayer must attach to sa_modern's current player handle and map it to the MTA client entity/pool reference expected by CClientPed.
- Connect _CreateLocalModel/_ChangeModel/_DestroyLocalModel to streaming, model-reference and local-player model-assignment operations. Keep the new lease until a successful swap; release it only after the old model is no longer assigned.
- Implement task manager, weapon, clothes, animation and vehicle occupancy methods before allowing those CClientPed code paths to execute.

### Gate D — multiplayer

- Add remote ped/vehicle/object handles and mutation.
- Add MTA sync and input forwarding, vehicle seat/occupant relinking, custom archive/model resource handling, and renderer-neutral HUD/radar/chat/nametag output.
- Only then load the deathmatch client in the embedded Core.

Current state: the host ABI and typed session are implemented in source, and the MTA x64 SDK contains the consumer/session classes. No concrete CGame, CMultiplayer or CPlayerPed adapter consumes them yet; no playable x64 MTA client is available.
