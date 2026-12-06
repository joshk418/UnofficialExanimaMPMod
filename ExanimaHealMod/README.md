# ExanimaHealMod

Standalone heal mod for the Unofficial Exanima Multiplayer Mod (UEMM) fork.

## Use

1. Install UEMM as usual.
2. Start `Play UEMM + Heal.cmd` instead of `Exanima Co-op.exe`.
3. In game, press `F8`, or click the heal button in the bottom-right corner of the game window.

`Play UEMM + Heal.cmd` starts `heal_watcher.exe` first, waits for `exanima_coop.dll`, then injects `heal_spell.dll`. Start the watcher before Exanima; the launcher handles that.

By default, `F8` restores **0.05 red health** for **0.25 Focus**. The red bar maximum is **0.25** and full Focus is **1.0**, so four heals cost a full Focus bar and restore **0.20 red health** (80% of the red bar). The full 0.25 Focus is charged even when the last heal is clipped by the 0.25 red maximum.

A press is refused when:

- red health is at or below `dead_threshold` (you are dead);
- red health is already at `red_max` (full);
- Focus is effectively zero (below `0.000001`), or below `focus_cost` with `partial_cast` off;
- the `cooldown_ms` timer has not elapsed.

Refused presses cost no Focus and do not start the cooldown.

With `partial_cast` on (the default), a press with Focus below the full cost is scaled instead of refused: all remaining Focus is spent and the heal is reduced by the same fraction. At the default ratio of 0.05 red per 0.25 Focus, 0.10 Focus restores 0.02 red health. The exchange rate is unchanged, so no Focus is ever stranded below the threshold. The proportional cost is charged even when the heal is clipped by the red maximum, like a full cast.

## In-game button

The mod draws a spell button inside the game window, next to the bottom-right corner. It shows a white cross, a blue bar with your current Focus, and the same rules as the hotkey:

- clicking it casts the heal exactly like `F8` (the click is consumed, so the game does not also react to it);
- a grey wipe covers the button while the cooldown runs;
- the border turns dark red when dead, grey when already at full red health, amber when Focus is below the full cost (the cast is scaled down by `partial_cast`, not refused, unless Focus is zero);
- it only appears once a player character is located, so menus and the main screen stay clean.

The button is drawn by hooking the game's OpenGL `wglSwapBuffers` call (via MinHook) and rendering a small overlay each frame; it never touches the game's own spell or UI data. UEMM's chat uses the same render path, and the two hooks coexist. The `hotkey` remains available as a backup trigger.

## Light

On by default. The button row shows two buttons: the cross heals with `F8`, and a lantern button to its left switches the **light** on and off with `F9` (or by clicking it). Set `"light_mode": "off"` in `bin/config.json` to remove the light entirely.

The light costs nothing, never refuses, and works while dead. It brightens your view for the whole session: the area around your character is lifted in brightness, up to 2.5 times at the default `light_glow`, with a slight warm tint and a gentle flicker. It is meant for co-op groups who are tired of one player holding a torch: each player switches it on on their own PC, so everyone sees and nobody gives up a hand.

The on/off state is remembered in `%APPDATA%\ExanimaHealMod\light_state.txt`, so it is still set the next time the game starts. A fresh install starts with the light off, so the first `F9` switches it on. With `light_auto` on (the default) it comes back by itself after a level change.

What it is not: this is a screen effect, not one of the game's own lights. It makes dark detail visible but does not cast shadows or light the scene through the game's renderer, and the player is assumed to be near the centre of the view. The plan for a true torch-like light (borrowing one of the level's actual lights and moving it with you) is researched in `docs/light-spell-viability.md`.

The lantern button shows an amber frame while the light is on and a grey one while it is off. Like the heal button, it only appears once a player character is located, so menus stay clean.

## Light probe

`F10` runs a research probe any time a character is in play; it works in every `light_mode`. Each press writes a snapshot to `%APPDATA%\ExanimaHealMod\light_probe.txt` and takes a few seconds:

- a movement diff of the player struct (walk around for the 1.5 seconds after the press; floats that moved are the position candidates the future in-game light needs);
- every `TLightSource`-class object the engine has alive (Delphi class metadata is located, candidate vtables counted, the first instances dumped);
- the code sites that manage the game's object light list.

Run it once standing still, once while walking, once with a torch equipped and once without; the diffs map out what a real light looks like in memory. The probe never writes game memory.

## Configuration

Edit `ExanimaHealMod\bin\config.json`. That is the copy beside `heal_spell.dll`; the DLL reads it once when it loads. Restart the game after changing it.

| Key | Default | Meaning |
| --- | --- | --- |
| `hotkey` | `"F8"` | Trigger key. Supports `F1`-`F24`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown`, or one character. Works only while the game is the foreground window. |
| `heal_amount` | `0.05` | Red health restored per accepted press. Clamped to `0.001`-`0.25`. |
| `focus_cost` | `0.25` | Focus spent per accepted press. Clamped to `0.0`-`1.0`. |
| `red_max` | `0.25` | Maximum red health used for the full check and the heal cap. Clamped to `0.01`-`0.25`. Keep the game's value. |
| `dead_threshold` | `0.005` | At or below this red health, healing is refused. Clamped to `0.0`-`0.05`. |
| `cooldown_ms` | `1000` | Minimum time between accepted heals, in milliseconds. Clamped to `0`-`60000`. |
| `probe_only` | `false` | If `true`, logs the values but does not change health or Focus. Use for testing. |
| `overlay` | `true` | Draw the clickable heal button in the game window. |
| `partial_cast` | `true` | With Focus below `focus_cost`, spend all remaining Focus and heal proportionally instead of refusing. Set `false` to require the full cost. |
| `overlay_size` | `64` | Button size in pixels. Clamped to `24`-`192`. |
| `overlay_margin_x` | `24` | Horizontal distance from the game window's right edge. Clamped to `0`-`1024`. |
| `overlay_margin_y` | `24` | Vertical distance from the game window's bottom edge. Clamped to `0`-`1024`. |
| `focus_cap` | `1.0` | Loaded but not used by the current build. |
| `allow_knocked_out` | `true` | Loaded but not used by the current build. |
| `light_mode` | `"screen"` | Light: `screen` (the brightening toggle on `light_hotkey`) or `off`. |
| `light_hotkey` | `"F9"` | Switch the light on or off. Same key names as `hotkey`. |
| `light_probe_hotkey` | `"F10"` | Run the light research probe. |
| `light_glow` | `0.5` | Strength of the light: how much the view is brightened (up to 5 times this value at the centre) and tinted. Clamped to `0.05`-`1.0`. |
| `light_auto` | `true` | Bring the light back automatically after a level change. |

The default ratio is **0.2 red health per 1.0 Focus** (`0.05 / 0.25`). To make healing cheaper or stronger, change `heal_amount` and `focus_cost`; the DLL applies the clamps above.

## Versioning

`ExanimaHealMod/VERSION` holds the heal mod's own version, for example `0.1.0`. It is independent of the co-op mod's version:

- releases are tagged `heal-v<version>`, so a new release is cut by bumping this file rather than by deleting the previous one;
- the release asset is `UEMM-<co-op version>-Heal-<version>.zip`;
- the DLL logs `heal_spell <version> loaded` at startup, and `HEAL-MOD.txt` inside the zip states the version.

Bump the patch number for fixes, the minor number for features, and the major number when the baseline changes (a new game build, or re-verified offsets).

## Logs

- `%APPDATA%\ExanimaHealMod\watcher.log`
- `%APPDATA%\ExanimaHealMod\heal_spell.log`
- `%APPDATA%\ExanimaHealMod\light_probe.txt` (written by the light probe)

## Build

Requires Windows x64, CMake 3.20+, Ninja, and Visual Studio with the C++ toolchain.

```bat
cmake -S ExanimaHealMod -B ExanimaHealMod/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build ExanimaHealMod/build
```

The binaries use the static MSVC runtime. Output goes to `ExanimaHealMod/bin`.

## Compatibility

Verified against Exanima `V 0.9.5.2g` (Steam build `25803178`). The mod uses fixed memory offsets; a different game build may not work. The game renders through OpenGL (loaded dynamically, no Direct3D); the overlay hooks `wglSwapBuffers` in `opengl32.dll` and gives up gracefully (hotkey only) if the hook or the GL context does not behave.
