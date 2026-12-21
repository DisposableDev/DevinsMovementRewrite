# Where to change the game

This repository is a source archive. It doesn’t accept contributions.
Use this map if you’re exploring the code or working on your own fork.

| Feature | Start here |
| --- | --- |
| Movement | [Mario state and actions](../src/game/mario.c) · [Movement steps](../src/game/mario_step.c) |
| Combat | [Interactions](../src/game/interaction.c) · [Punches](../src/game/mario_punch.c) · [Object behaviours](../src/game/behaviors/) |
| Collision | [Finding floors, walls and ceilings](../src/engine/surface_collision.c) · [Loading terrain](../src/engine/surface_load.c) |
| Camera and graphics | [Camera](../src/game/camera.c) · [Scene rendering](../src/game/rendering_graph_node.c) |
| Menus | [File Select](../src/menu/file_select.c) · [Pause](../src/game/ingame_menu.c) · [Options](../src/game/game_options_menu.c) |
| Saves and statistics | [Save files](../src/game/save_file.c) · [Stat storage](../src/game/player_stats.c) · [Tracking](../src/game/player_stats_tracking.c) |
| Models and levels | [Actors](../actors/) · [Courses](../levels/) · [Physics Lab](../levels/physics_lab/README.md) |
| Audio | [Audio engine](../src/audio/) · [Music and samples](../sound/) · [RSP audio assembly](../asm/rsp_audio.asm) |
| Object scripts | [Behaviour definitions](../src/behavior_data.c) · [Behaviour functions](../src/game/behaviors/) |
| Text | [Character map](../text/charmap.txt) · [Course names](../text/courses.h) |
| Asset extraction | [Manifest](../assets/manifest.json) · [Extractor](../tools/extract_assets.py) |
| Build and linking | [Makefile](../Makefile) · [Segment rules](../make/segments.mk) · [Linker script](../make/sm64.ld) |

## Example: changing how Mario climbs

Trees and poles share climbing actions in
[`mario_actions_automatic.c`](../src/game/mario_actions_automatic.c).
[Build the game](building.md#4-build-the-game) before and after your edit.
Compare Mario’s facing direction, animation and controls on each build.
Try grabbing a tree from both sides of a slope, climbing a pole and jumping
off near the top.

The full development checkout also includes a host test for climbing.
Run `python3 tests/run_regressions.py --case fixes.pole_holding_climbing_facing`
there. The public ZIP omits the test suite.

## Editing assets

The ZIP contains the game inputs needed for a normal build. Use the full
checkout to edit the optional authoring scripts. Extraction can overwrite generated
files in `assets/rom/generated/`. Check [asset sources](asset-sources.md) for
credits and conversion notes.
