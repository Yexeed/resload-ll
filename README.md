# resload-ll

Hot-reload active resource packs in Minecraft Bedrock without leaving the world or restarting the game.

Port of [oriumgames/resload](https://github.com/oriumgames/resload) for **LeviLamina Client** (Windows x64, including Linux setups via BedrockOnLinux).

Original `resload` targets `mcpelauncher` (Android ARM64) and patches vtable slots by hand using per-build offsets. LeviLamina already exposes `MinecraftGame` and `ResourcePackManager` through its SDK/PreLoader, so this port calls the same three reload methods directly without hardcoded offsets or signatures.

## Target

- Minecraft Bedrock `1.26.60.5`
- LeviLamina Client `26.60.x` (`win-x64`)

## Usage

Hotkeys (work both in-world and in menus):

| Hotkey | Action |
| --- | --- |
| `F3 + T` | Reload textures, atlases, models, and UI |
| `F3 + U` | Reload JSON UI only |
| `F3 + M` | Reload entity geometry and animations |

Client commands (in-world):

- `/resload` or `/resload all` — full reload
- `/resload ui` — UI only
- `/resload geo` — geometry + animation

Changes to existing files are picked up. Newly added or deleted files are not, because the pack repository is not rescanned.

## Install

Download `resload-ll-client-windows-x64.zip` from Releases (or build with `xmake`) and either:
- import the `.zip` in BedrockOnLinux's Mods tab, or
- unpack `resload-ll/` into `<minecraft-dir>/mods/`.

## Build

Requires Windows x64, `xmake`, and `clang-cl` (LLVM 22):

```sh
xmake repo -u
xmake f -a x64 -m release -p windows --target_type=client -y
xmake -y
```

Output is written to `bin/resload-ll/`.

## Credits

All credit for the idea and engine reload path goes to [oriumgames/resload](https://github.com/oriumgames/resload).
