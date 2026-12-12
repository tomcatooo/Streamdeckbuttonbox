# F1 25 for Sim-QVFR (community mod)

A [Sim-QVFR](https://github.com/Williem3/Sim-QVFR) game mod that brings quad-view foveated rendering (QVFR) to F1 25,
built on the Sim-QVFR mod SDK 2.0.3.

**Status: stage 1 of the SDK's ladder (rungs 1 and 2).** The launcher lists F1 25 and the core loads this mod in the
game: it logs the exe's hash, the launch mode, the VR session and its frame rate. It does **not** draw quad views yet:
`has_qvfr` answers 0, so the game renders exactly as it would without Sim-QVFR.

## Ground rules

These rules hold for every stage of this mod:

- **No game files are changed.** Nothing in the game's folder is written, replaced or added. That includes
  `openvr_api.dll`, which is why `mod.json` has no `openvr` entry (that entry swaps the game's DLL).
- **No game code or memory is touched.** No hooks on the game's functions, no reads or writes of its memory, no
  `patchesGameCode`. Any later rendering work stays at the graphics API layer (D3D12 and DXGI), which is what overlays
  and capture tools use.
- **The anti-cheat is respected.** `mod.json` lists EA's anti-cheat process (`antiCheat`), so Sim-QVFR stays off and
  only logs while it runs. It deliberately has **no** `antiCheatStart`, so the mod never runs inside a protected launch.
  Nothing here disables, bypasses or hides from an anti-cheat, and nothing about one goes in this repository.

## What F1 25 looks like to Sim-QVFR

| Question | Answer | What it means |
| --- | --- | --- |
| Free in Sim-QVFR? | Yes | Not one of Sim-QVFR's own games |
| Graphics API | Direct3D 12 | The core's per-draw services (`d3d11_hooks_*`, multi-view) are D3D11 only. A D3D12 mod hooks the API itself |
| VR path | OpenVR (SteamVR / Oculus), not OpenXR | Sim-QVFR is an OpenXR layer: the game must reach OpenXR through OpenComposite |
| Anti-cheat | EA Javelin | See "Blockers" below |
| Steam | App id 3059520, folder `F1 25`, exe `F1_25.exe` | In `mod.json`. Check them against your install |

## Blockers before quad views (stage 2)

1. **EA Javelin.** If it runs on every launch, Sim-QVFR stays off every time, as this mod's `antiCheat` entry asks.
   The only way past that is the SDK's online route: `antiCheatStart`, a DLL signed with your own code-signing
   certificate, and **Allow online** in the launcher. Even then, EA's anti-cheat may act on any D3D12 hook in the
   game's process, at the player's own risk of a ban. That is your decision to make. This mod doesn't take it for you.
2. **OpenVR to OpenXR without touching game files.** That rules out the per-game OpenComposite DLL. The way in is
   OpenComposite's system-wide install (it switches the OpenVR runtime, not the game's files). The core's layer
   chaining is documented for the per-game install only, so the system-wide route needs testing.
3. **How the eyes reach OpenXR.** The core's D3D12 compositor composes only one double-wide swapchain image, each eye
   half of it. Through OpenComposite, F1 25's eyes may arrive as two swapchains, which isn't composed today. The
   session log shows which it is.
4. **Drawing the focus views on D3D12.** This is the SDK's "focus-image path": hook D3D12 (command lists, queue) and
   draw each eye's scene a second time into focus-sized targets, with the game's camera projection narrowed. F1 25's
   engine is deferred, with TAA and screen-wide post-processing, so this is research work. It needs RenderDoc or PIX
   captures from an offline launch first.

## Build

On Windows, with Visual Studio 2022+ (C++ workload) and CMake 3.21+:

```
cmake -S . -B build -A x64
cmake --build build --config Release --target sqvfr_mod_zip_f125
```

This writes `build/sqvfr-mod-f1-25-qvfr-0.1.0.zip`. The SDK's headers and CMake helper (MIT) are vendored in `sdk/`.

## Install and test (rungs 1 and 2)

1. Install Sim-QVFR 2.0.3 or newer.
2. Drop the zip on the launcher window, then press **Approve** in **Settings > Mods**. Or, while you develop, set this
   under `[mods]` in `sim-qvfr.ini`:
   `developer_mode=1` and `developer_folder=<this folder>\build\mods\Release`.
3. **F1 25** appears in the rail. If Steam doesn't find it, use **Choose folder…** on its Game tab.
4. Launch it in VR, then open **Game › Get help › Open logs folder**. The session log should have
   `game: F1 25's mod loaded from ...` and then the `f125 mod 0.1.0 ...` and `f125: exe sha256 ...` lines.
   If it says `mod not loaded (... anti-cheat ...)`, that is blocker 1, working as intended.

Please send the session log back: it answers blockers 1 to 3.

## Licence

MIT. Online play with any mod is at the player's own risk: anti-cheats may act on any tool in the game's process.
