# Element 115 (backend, build glue and docs)

Unofficial, personal-use native port of the zombies mode of a 2010 first-person shooter, for **macOS (arm64, Vulkan over MoltenVK)** and **Android (arm64)**.
Independent project, not affiliated with or endorsed by the original game's publisher or developer.

**No game data is included anywhere in these repositories.** You need your own legally obtained copy of the game files.

## The four repositories
| Repository | Goes in | What it is |
|---|---|---|
| `element-115-backend` (this one) | `native/` | D3D9-to-Vulkan/GLES layer (`h0/vk`, `h0/gles`), compatibility headers (`h0/compat`), shader tools, docs |
| `element-115` | `native/h0/harness2` | harness: HUD, touch controls, menus, audio, loading video, per-map client scripts, Mac window |
| `element-115-zdec` | `native/zdec` | game-logic port (fork of a public reconstruction, see its `PROCEDENCIA.md`) |
| `element-115-android` | `native/nativeapp` | Android app and packaging |

Clone them into that layout:

```
native/                      <- this repository
  h0/                        (from this repository)
    harness2/                <- element-115
  zdec/                      <- element-115-zdec
  nativeapp/                 <- element-115-android
  third_party/               <- see THIRD_PARTY.md
```

## macOS
See `docs/JUGAR_MAC.md` (written for the author's setup: Apple silicon, MoltenVK, your own game files). The entry point is `native/h0/harness2/jugar_mac.sh`.
Pointing the build at your game data is done with environment variables described there; nothing is downloaded for you.

## Android
`native/nativeapp/build.sh` (JDK 21, Android NDK 28). The app expects your own game files in its external files folder; `native/nativeapp/deploy_data.sh` copies them from a folder on your computer.

## Status
Work in progress, tested mainly on one Mac (M1) and one foldable phone. Expect rough edges. `docs/PENDIENTE.md` lists what is missing (in Spanish).

## License
No license has been chosen yet; until one is added all rights are reserved by the author. Third-party components keep their own licenses (see `THIRD_PARTY.md`).
