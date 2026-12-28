# sa_modern MTA host API

This folder contains the draft C ABI shared between the sa_modern game executable and the x64 MTA game adapter.

- MtaSaModernApi.h defines ABI version 1 and the initial lifecycle, frame, local-player, entity, streaming and input function table.
- The API implementation does not exist yet. The sa_modern executable does not export MTA_SaModern_GetApi at this point.
- No MTA module consumes this header yet. It is not a loader, not a game adapter and not a playable client.

## ABI rules

1. Keep the interface C-compatible. Do not expose C++ classes, STL types, RenderWare structures or raw pointers to game entities.
2. Append fields to MtaSaModernApi only. Do not reorder or change existing fields once an implementation ships.
3. Check both abi_version and struct_size before calling a field.
4. Use fixed-width integer types and opaque 64-bit entity handles.
5. Engine mutations must run on the game main thread. Off-thread calls must return MTA_SAMODERN_WRONG_THREAD unless a function is explicitly documented as thread-safe.
6. Unsupported operations must return MTA_SAMODERN_UNSUPPORTED; they must never report success without applying the operation.
7. Callbacks are invoked by the engine on documented lifecycle points. Registration, replacement and teardown must be safe against shutdown and re-entrancy.
8. Handles must become invalid when the entity is destroyed. Reused engine slots must not accidentally validate stale handles; use a generation component internally.

## Next implementation steps

1. Export MTA_SaModern_GetApi from the sa_modern x64 executable and implement lifecycle/frame callbacks.
2. Add the x64 game_sa_modern MTA module which resolves the export and implements the lifecycle part of MTA's CGame SDK.
3. Add entity and streaming operations used by local-player creation and the first remote ped.
4. Replace retail address-hook dependencies in multiplayer_sa with sa_modern callbacks.
