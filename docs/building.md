# Building the game

These instructions cover Debian and Ubuntu on x86-64. If you just want to play,
see [patch downloads](#uploaded-releases) and [Project64 settings](#project64-and-lunas-project64).

Start in the folder containing `Makefile`. If you already have the compiler
and your base ROM, skip to [building the game](#4-build-the-game).

## 1. Install host packages

This includes the tools for building the game and compiler, plus Pillow and NumPy
for asset generation and previews:

```sh
sudo apt update
sudo apt install build-essential python3 python3-pil python3-numpy git \
  bsdextrautils curl ca-certificates bzip2 patch texinfo libmpfr-dev \
  libmpc-dev zlib1g-dev
```

## 2. Install the N64 compiler

Use GCC **16.2.0** targeting `mips64-elf`. Skip installation if you already have
that toolchain. Building it from source can take a long time; this is a one-time
setup, separate from building the game.

Run the following block from any directory. It downloads the pinned libdragon
recipe, verifies its checksum, and installs into `$HOME/.local/n64-gcc-16.2`.
The parentheses keep your shell in its original directory when the block finishes.

```sh
(
  set -e
  mkdir -p "$HOME/n64-toolchain-build/build"
  cd "$HOME/n64-toolchain-build"

  curl -fL \
    https://raw.githubusercontent.com/DragonMinded/libdragon/e356bf3f56f7afbf7e5246329562f145965cfdfc/tools/build-toolchain.sh \
    -o build-toolchain.sh

  echo '5e1a604d44acd5bf6d92fd0bb5eba0bfaf1b2a8446378227200cf1a9bf2f55de  build-toolchain.sh' | sha256sum -c -
  N64_INST="$HOME/.local/n64-gcc-16.2" BUILD_PATH="$PWD/build" JOBS="$(nproc)" \
    bash build-toolchain.sh
)
```

If you used the installer above, check the compiler and target:

```sh
"$HOME/.local/n64-gcc-16.2/bin/mips64-elf-gcc" -dumpfullversion
"$HOME/.local/n64-gcc-16.2/bin/mips64-elf-gcc" -dumpmachine
```

Expect `16.2.0` and `mips64-elf`. Make looks in that directory automatically.
If you installed the compiler elsewhere, set its prefix in the same terminal
before step 4. Replace the example directory and keep the trailing dash.

```sh
export N64_TOOLCHAIN_PREFIX=/path/to/toolchain/bin/mips64-elf-
```

## 3. Supply and verify the base ROM

Place your own **North American, big-endian** copy of Super Mario 64 in the
project root. Name it `baserom.us.z64` and run:

```sh
echo '9bef1128717f958171a4afac3ed78ee2bb4e86ce  baserom.us.z64' | sha1sum -c -
```

Continue when you see `baserom.us.z64: OK`. Renaming a byte-swapped ROM
doesn’t convert it. Make extracts the assets on the first build.

## 4. Build the game

Run `make` from the project root. Open **`build/release/sm64.z64`** in your
emulator. The same ROM detects 4 or 8 MiB at startup. Press Start at Mario’s
head to open File Select. Physics Lab requires 8 MiB.

For testing, `make RAM_MB=4` writes `build/release_4mib/sm64.z64` and limits
the game to 4 MiB even when an Expansion Pak is installed.

Make uses all available CPU cores by default. Add `-j2` to limit it to two jobs.
Developer builds with `USE_DEBUG=1` use `build/debug/` and require the debug SDK library.

For a reproducible ROM, extract each source release into a fresh directory
and use the same base ROM, toolchain and build options. Earlier 0.2.0 archives
could link files in a different order depending on the host language settings.
Make now sorts each group of inputs consistently. Compare the SHA-1 printed
at the end of each build.

The default build checks two bundled optimization profiles, one for rendering
and one for math. With `RENDERER_PROFILE=auto` and `MATH_PROFILE=auto`, each
unit uses its profile only when the compiler settings, flags and inputs match.
You can install the documented GCC 16.2.0 toolchain in a different directory.
Make checks the compiler version, target, driver rules and optimization settings.
It uses local compiler file hashes to trigger a rebuild if you replace GCC.
Forcing `RAM_MB=4` changes those inputs and both units compile without feedback.
The ZIP includes the default release manifests. Debug builds and builds
with `RESIDENT_ZERO_BSS=0` need the full checkout to use profile feedback.
Use `make RENDERER_PROFILE=1 MATH_PROFILE=1` to require both matches, or set
both options to `0` to disable feedback.

## Inspect the build without compiling

`make -s print-build-paths` prints the configuration and output paths without
building. Repeat any options you passed to Make, such as `RAM_MB=4`.
For a full preview with `make -n`, Make needs the host tools and extracted
assets. A normal build prepares them automatically. To preview a fresh
checkout before compiling the game, supply the base ROM from step 3 and run

```sh
make -C tools
python3 tools/extract_assets.py
make -n
```

The first two commands write local build inputs. The last prints the game
build commands without executing them.

## Common problems

| Problem | What to check |
| --- | --- |
| Compiler installation fails | Check the host packages above and `~/n64-toolchain-build/build/build-toolchain.log` |
| Cross compiler cannot be found | The installation directory, `PATH`, or an explicit `N64_TOOLCHAIN_PREFIX`; verify the compiler version |
| Extraction fails or a ROM hash differs | The filename, big-endian format and hash above |
| Missing SDK file or library | [Verify or restore the bundled dependencies](build-dependencies.md#check-or-restore-files) |
| Build runs out of host memory | Retry with `make -j2` to limit parallel jobs. `RAM_MB` controls the console's memory limit. |

## Upgrading a save from 0.1.0

**Back up your entire 32 KiB SRAM save before opening it in 0.2.0.** Close the
emulator first. Keep the original with 0.1.0 and use a copy for 0.2.0. If the
new ROM opens an empty file menu, check the save path and filename before
starting a new game. Some emulators use the ROM filename to find the save.
Use the in-game save for the upgrade. Emulator save states can depend on the
exact ROM version.

0.2.0 reads 0.1.0 stars, course coin scores, statistics, best times and saved
settings. The old menu navigation setting applies to both menus. Movement and
camera controls inherit the old deadzone. New counters start at zero.

Qualifying best times earn Speedy automatically. To earn Least Combat or
Least Pickups, replay the mission in 0.2.0. The old save lacks the information
needed to verify those badges. Hat Trick requires all three in one attempt.

Save in-game, then close and reopen the game to check your progress. Keep
the backup if you might return to 0.1.0. The older game cannot read all the
new records.

Let each save, copy or erase finish before resetting or powering off. If a
copy or erase buzzes and stalls, retry it. After an interruption, reopen
the save in 0.2.0. The game resumes a recorded copy or erase automatically.
If it stopped before recording the operation, the previous file remains.

Keep the source file intact until the copy finishes. If the game cannot read
the source, the destination may appear empty. Check your storage and reload
in 0.2.0 before reusing that slot. Use your original backup to return to
0.1.0, which cannot recognize an unfinished operation.

## Project64 and Luna's Project64

The default ROM supports either RAM setting. If prompted for a save type,
choose **32 KB SRAM**. The game selects 32 kHz audio at 60 Hz and 30 kHz in
PAL 50 Hz mode.

**Framebuffer warning at startup**

1. Open the settings for your active video plugin. In GLideN64, enable
   **Frame buffer → Emulate frame buffer**. In Project64 Video, enable
   **Emulation Settings → Enable frame buffer emulation**. Leave **Read every frame** off.
2. Save the setting, close the emulator completely and reopen the ROM.
   **Restart** on the warning screen shows these instructions. A soft reset skips the check.
3. If the setting is already enabled and the graphics look correct, select
   **Ignore**, then **Continue**. Some plugins keep the buffers on the GPU,
   where the game can’t see them. The check runs again on the next hard boot.

**No sound or popping in the left channel?** On Project64 3.0.1 with
Project64 Audio, use the bundled Project64 RSP. Pairing that audio plugin
with ParaLLEl-RSP caused this problem in testing.

### Recommended ParaLLEl settings

These combinations were tested under Wine with music, sound effects and
Vanish Cap transparency. The tests used the Vulkan workaround below.
Project64 4.x was not part of these tests.

| Setting | Project64 3.0.1 | Luna's Project64 3.7.3 |
| --- | --- | --- |
| Video | LINK's ParaLLEl-RDP 1.3.3 | LINK's ParaLLEl-RDP 1.3.3 |
| RSP | Bundled Project64 RSP (`RSP 1.7.dll`) | ParaLLEl Launcher RSP 1.1.2 (`parallel-rsp.dll`) |
| Audio | Bundled Project64 Audio (`Project64-Audio.dll`) | LINK's Azimer's Audio 0.70 WIP 10 (`AziAudio.dll`) |
| Graphics HLE | Off | Off |
| Audio HLE | Off | Off (default) |

On **Project64**, place `pj64-parallel-rdp.dll` in `Plugin/GFX`.
On **Luna’s Project64**, start with the **ParaLLEl Accurate Fast** profile.
Luna includes both ParaLLEl plugins. Its audio test used an older 30 kHz build.

**Wine startup workaround.** Both tests used a copy of LINK's ParaLLEl-RDP
that requests Vulkan 1.3. On Wine WoW64 with AMD RADV 25.2.8, the stock 1.3.3
plugin requested Vulkan 1.1 and failed to load `vkResetQueryPool`. Luna showed
`CN64System::EmulationStarting: Exception caught` at line 762. If you encounter
this failure, use GLideN64 or build the plugin with `VK_API_VERSION_1_3` in
[`parallel_app_info`](https://github.com/Luna-Project64/pj64-parallelrdp/blob/a0cc440cbe81a271525f4203384fecfc7b2a19ea/src/parallel_imp.cpp#L492).

### GLideN64 alternative

Enable **Graphics HLE** for GLideN64. In Luna's Project64 3.7.3, also apply
these settings in GLideN64.

1. Under **Frame buffer**, enable **Emulate frame buffer** so 3D geometry appears.
2. Under **Emulation**, uncheck **Store compiled shaders for performance**
   to prevent geometry disappearing on subsequent launches.
3. Save and close Luna. Launch the ROM twice to check that the logo and
   castle grounds render on both launches.

## Uploaded releases

### Patches

- [SM64 ROM Hacks](https://www.sm64romhacks.com/hacks/devins-movement-rewrite)
- [romhack.ing](https://romhack.ing/database/content/entry/vYff-1NnRmic486Q35jV0Q/devin-s-movement-rewrite)
- [Romhacking.net](https://www.romhacking.net/hacks/10135/)
- [ROM Hack Plaza](https://romhackplaza.org/romhacks/devins-movement-rewrite-nintendo-64-romhack)
- [Romhacking.com](https://romhacking.com/hack/devin-s-movement-rewrite)

### Source code

This checkout contains DevinsMovementRewrite **0.2.0**. See the
[changelog](0.2.0%20Changelog.md) for changes in this version.

- [GitHub source repository](https://github.com/DisposableDev/DevinsMovementRewrite)
- [Previous release · 0.1.0 source ZIP](https://disposablearts.neocities.org/files/devinsmovementrewrite/v0-1-0/DevinsMovementRewrite-v0.1.0-source.zip)
