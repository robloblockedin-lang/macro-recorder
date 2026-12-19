# Macro Recorder (Geode)

Frame-accurate input macro recorder / player.

## Keybinds (changeable in mod settings)
- F6: start/stop recording (restarts the level)
- F7: playback on/off (restarts the level)
- F8: stop recording or playback

Macros save to the mod's save dir as `macro.bin` when recording stops.

## Build
1. Install the Geode SDK and CLI (https://docs.geode-sdk.org/getting-started/)
2. `geode build` in this folder (or `cmake` + build with GEODE_SDK set)

## Speedhack compatibility
Inputs are stored by physics step number, not real time or delta time. Speedhack
mods only change how fast time passes, so macros replay the same at any speed.
