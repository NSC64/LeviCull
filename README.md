# LeviCull

Client render-culling mod for Minecraft Bedrock Edition, built on
[LeviLamina](https://github.com/LiteLDev/LeviLamina) 26.60.x
(Minecraft 1.26.60.x client).

## Features

- **Entity distance culling** — actors beyond `entityRange` blocks
  from the camera are not rendered (default 64, `0` = unlimited).
- **Block-entity distance culling** — chest/furnace/beacon/etc.
  renderers beyond `blockEntityRange` blocks are skipped
  (default 48, `0` = unlimited).
- Counters are logged through the mod logger (`render seen=…,
  culled=…` every 20k renders).

## Install

Requires LeviLamina 26.60.x on a supported (1.26.60.x) GDK client
instance (e.g. via LeviLauncher):

- LeviLauncher: **Manage Mods → Import** → choose
  `LeviCull-client-windows-x64.zip` (or the `.dll`).
- Manual: copy the `LeviCull/` folder into the instance's `mods/`
  directory next to `LeviLamina/`.

## Configuration

First start writes `mods/LeviCull/config/config.json`:

```json
{
    "enabled": true,
    "entityRange": 64.0,
    "blockEntityRange": 48.0,
    "logStats": true
}
```

Restart the game after editing.

## Build

Requires [xmake](https://xmake.io) and an LLVM/clang-cl toolchain
(MSVC ABI). GitHub Actions (`.github/workflows/build.yml`, Windows
runner) builds the client package to `bin/LeviCull/`:

```sh
xmake f -a x64 -m release -p windows --target_type=client -y
xmake -y
```

## Notes

Reverse-engineering findings behind this mod (custom WineGDK/LL
vtable layouts, D3D11 fallback path, why engine-side section
frustum culling leaves entity distance as the safe external win)
are documented in the parent `cull` project README.
