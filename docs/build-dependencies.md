# Build dependencies and provenance

For a normal build, install the [compiler and host packages](building.md).
The project includes the SDK files, runtime libraries and audio tools.
You only need one base ROM, `baserom.us.z64`.

## Check or restore files

For a public ZIP, run `sha256sum -c SHA256SUMS` beside the downloaded archive
and checksum file. If a bundled file is missing from your working copy,
extract the verified ZIP into a fresh directory and compare the two copies.

The full development checkout includes the manifest and importer used to
verify the 92 bundled dependencies. From that checkout, run

```sh
python3 tools/import_build_dependencies.py --from-tree .
```

An intact checkout reports `Verified dependencies; copied 0 missing files.`
If a file is missing, supply a second, intact copy of the source tree:

```sh
python3 tools/import_build_dependencies.py --from-tree /path/to/intact/checkout
```

The importer checks the source files before copying anything. It refuses
to overwrite files whose hashes differ. If that happens, compare the named
file with the original and preserve any local edits before replacing it.

For distribution, see the [source release guide](source-release.md)
and [licence](../licence.md).

## Dependency overview

| Input | How the build obtains it |
| --- | --- |
| GCC 16.2 and cross Binutils | Installed separately; configure the prefix in [building](building.md) |
| GNU 2.30 linker and `libbfd` | Bundled fallback, with identities pinned in the manifest |
| SDK headers, target archives and RSP inputs | Bundled inherited dependencies, with existing notices |
| SDK audio-tool source | Bundled; Make builds the required host tools |
| Goddard library | Built from repository source into the build directory |

## Compiler and linker

Make prefers the linker that comes with the selected `mips64-elf` toolchain
(Binutils 2.45 with the recommended compiler). For a specific linker, pass
`LD=/path/to/linker`. To reproduce older builds on x86-64 Linux, use
`make LD=tools/mips64-elf-ld`. This bundled GNU 2.30 linker supports
`elf32ebmip` and loads `tools/libbfd-2.30.so` through `LD_LIBRARY_PATH=./tools`.

### Rebuilding the compiler

The observed GCC configure options, apart from the installation prefix, are:

```
--with-system-zlib --target=mips64-elf --with-arch=vr4300 --with-tune=vr4300
--enable-languages=c,c++ --without-headers --disable-libssp --enable-multilib
--disable-shared --with-gcc --with-newlib --disable-win32-registry
--disable-nls --disable-werror
```

Use the [pinned libdragon script](https://github.com/DragonMinded/libdragon/blob/e356bf3f56f7afbf7e5246329562f145965cfdfc/tools/build-toolchain.sh).
The [installation commands](building.md#2-install-the-n64-compiler) verify its
SHA-256. The script applies a VR4300 driver and multilib patch in `mips/t-n64`
and `mips/n64.h` that the configure flags alone won’t reproduce.

The checksum covers the script only. For a reproducible toolchain, also record
the versions and checksums of the archives it downloads. Keep the script’s
[licence](https://github.com/DragonMinded/libdragon/blob/e356bf3f56f7afbf7e5246329562f145965cfdfc/LICENSE.md).

### Rebuilding the bundled GNU 2.30 linker

The official [GNU Binutils repository](https://sourceware.org/git/binutils-gdb.git)
tag `binutils-2_30` has tag object
`9f23e6cb9534f793ad12bb174be3d091ddb753f3`, resolving to source commit
`8db5daf9efe8a6174d3b10ac7bba8c178836e9ce`. Its
[target configuration](https://sourceware.org/git/?p=binutils-gdb.git;a=blob_plain;f=ld/configure.tgt;hb=8db5daf9efe8a6174d3b10ac7bba8c178836e9ce)
selects `elf32ebmip` for `mips*-*-elf*`, matching the bundled linker.

From a separate build directory, configure the source with
`--target=mips64-elf --enable-shared --disable-nls --disable-werror` and run
`make all-ld all-bfd`. The original patches and configuration are unknown.
Compare the resulting ROM against one linked with the bundled binaries before
switching linkers.

The current host linker identities are:

| File | SHA-256 |
| --- | --- |
| `tools/mips64-elf-ld` | `5ae1a0e0ef17ee759381508d32988e4f4c9ea2e6070b8201dbfe965bf2f686e5` |
| `tools/libbfd-2.30.so` | `aea75a293e569aac340fb88b8ee1c93389c702733e0ae254e592a8ffb632d8ec` |

Preserve GNU source packages' `COPYING`, `COPYING3`, and file notices. The
[GPLv3](https://www.gnu.org/licenses/gpl-3.0.html) and
[GCC Runtime Library Exception](https://www.gnu.org/licenses/gcc-exception-3.1.en.html)
are the official notice routes. The exception applies where a file's notice
invokes it; a recipe link does not establish a redistributed binary's complete
corresponding-source provenance.

## Inherited prerequisites

The manifest lists 58 SDK headers, 11 audio-tool files, 10 microcode binaries,
five RSP wrappers, three target archives, three SDK object files and two host
linker files.

The three opaque objects are `lib/rspboot.o`,
`lib/PR/f3dex2/fifo/gspF3DEX2.fifo.o`, and `lib/PR/audio/n_aspMain.o`. The linker
script demands these files even when a microcode alternative contributes no
allocated section. Fresh exported-source builds exposed that requirement; a
list of allocated sections alone misses it. Goddard's archive is built from
checkout source into the build directory and is not an imported cached archive.

The SDK headers in `include/n64/` retain SGI and Nintendo notices. In particular,
`ultra64.h`, `PR/ultratypes.h`, `PR/abi.h`, `PR/mbi.h`, `PR/os.h` and several
`PR/os_internal*.h` files carry restrictions on copying and disclosure.
The project has no record of the original redistribution permission.

The public
[hackerlibultra source](https://github.com/HackerN64/hackerlibultra/tree/590b8faafb85a387d6be557fe31b9a2fbd4907c4)
builds an archive with GCC 16.2 without a reference SDK archive, but its output
already differs from the bundled library's machine code. No redistribution
grant for the inherited SDK files was established from that source tree.

### libnustd and libgcc

The current link uses four libnustd functions: `strncmp`, `strcat`, `memcmp`,
and `memset`. Independent source implementations or selected licensed libc
source could remove the NuSystem archive dependency, but require behavior
validation and would not automatically preserve the current ROM bytes.
Preserve the project ABI: `strncmp` takes a **signed `int n`** in
`include/libc/string.h`; the memory functions' byte counts use 32-bit `size_t`.
Do not silently replace that declaration with an unsigned count.

The bundled divide-break `lib/gcclib/divbreak/libgcc.a` identifies GCC
**11.1.0** in its object comments, despite the game now being compiled with GCC
16.2. Its exact source/configuration history and complete notices remain a
provenance gap. Silently linking GCC 16.2's runtime does not establish exact
reproduction. The [official exception FAQ](https://www.gnu.org/licenses/gcc-exception-3.1-faq.en.html)
distinguishes eligible linked programs from distribution of a standalone
runtime library.

### Audio build tools

The current tools Makefile requires these SDK-tool sources:

```
tools/sdk-tools/adpcm/{vadpcm_enc.c,vpredictor.c,quant.c,util.c,vencode.c,vadpcm.h}
tools/sdk-tools/tabledesign/{codebook.c,estimate.c,print.c,tabledesign.c,tabledesign.h}
```

They feed `vadpcm_enc`, `tabledesign`, and `aiff_extract_codebook`. No license
grant was found in those bounded files; the bundled README and
[upstream repository](https://github.com/n64decomp/sdk-tools) describe a Nintendo
SDK developer-tools decompilation. Public hosting does not supply permission.
Keep their current encoding behavior until any replacement is validated.

The separate `tools/audiofile` headers have LGPL 2.1-or-later notices, and
`audiofile.cpp` contains the LGPL 2.1 text. Retain those notices and the
[LGPL 2.1 license](https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html) when
distributing it. That grant does not clear the neighboring SDK-tool sources.
The bundled armips source contains MIT notices; retain notices for any newer
assembler and its declared submodules as well.

## Exact graphics microcode source generation

The [f3dex2 source at commit bd31393fd02b89e024b043c8c50c9a5a10143fb6](https://github.com/Mr-Wiseguy/f3dex2/tree/bd31393fd02b89e024b043c8c50c9a5a10143fb6),
assembled with [armips at commit 62adab4ef30da765f5cf22a451eb08a59c54dc8b](https://github.com/Kingcom/armips/tree/62adab4ef30da765f5cf22a451eb08a59c54dc8b),
reproduces all four bundled F3DZEX code/data blobs byte for byte. Include the
assembler's declared filesystem submodule. The host assembler was built with
GCC 13; the game's N64 compiler was unchanged. Older bundled armips and upstream
0.11 reject the required vector-register macro arguments.

The active `F3DZEX_NoN.bin` / `F3DZEX_NoN_data.bin` pair is upstream
**`F3DZEX_NoN_2.08I`**, despite the Makefile's 2.08J comment. The clipping pair is
**`F3DZEX_2.08J`** with a custom identification string: replace `.NoN` by four
spaces. There are six spaces between `F3DZEX` and `fifo` below. An upstream
`custom.mk` configuration that reproduces the clipping pair is:

```
NAME := F3DZEX_2.08J_header_match
DESCRIPTION := Bundled clipping ucode ID string
ID_STR := RSP Gfx ucode F3DZEX      fifo 2.08J Yoshitaka Yasumoto/Kawasedo 1999.
OPTIONS := CFG_G_BRANCH_W CFG_POINT_LIGHTING
```

Build `F3DZEX_NoN_2.08I` and the custom target with the pinned assembler, then
check generated `.code` / `.data` files against the manifest's corresponding
binary hashes. F3DEX2 point-light and L3DZEX alternatives have not been
reproduced from source.

The upstream [CC0 dedication](https://github.com/Mr-Wiseguy/f3dex2/blob/bd31393fd02b89e024b043c8c50c9a5a10143fb6/LICENSE)
does not clear others' underlying rights; paragraph 4(c) explicitly disclaims
that responsibility. Exact generation proves bytes, not Nintendo/SGI
permission. The SDK and provenance questions remain separate from successful
local reconstruction.
