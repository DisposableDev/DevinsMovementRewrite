# Preparing a source release

## Uploaded releases

Looking for the game? [Download a patch or the source](building.md#uploaded-releases).
The instructions below are for packaging your own checkout.

## Package contents

The public ZIP contains source, build tools, game inputs and documentation under
`DevinsMovementRewrite/`. Keep the [licence](../licence.md), [credits](../credits.md),
[asset sources](asset-sources.md) and [dependency notices](build-dependencies.md)
with the package.

The standard release excludes ROMs, saves, build outputs, Git history, local
settings, `fast64.json`, `llm/` and `tests/`. The ZIP keeps the file inventory outside
the archive, so there is no `SOURCE-MANIFEST.json` in the project root.
Anyone rebuilding the game needs their own
[US base ROM](building.md#3-supply-and-verify-the-base-rom).

Keep `tools/` when building. It provides asset extraction, host utilities,
audio and graphics conversion, both optimization profiles, linker support
and ROM finalization. The ZIP omits test automation, benchmarks, emulator
launchers, profiler scripts, optional asset authoring tools and the exporter.
The game uses the checked-in output of those authoring tools.
The fallback GNU linker and its library remain bundled. The dependency
importer, alternate profile manifests and automatic UNFLoader download
for `make load` and `make unf` require the full checkout.

## Standard re-packaging workflow

These steps require the full development checkout with at least one Git
commit. The exporter reads your working files, including uncommitted
changes and new files Git doesn’t ignore. The `development_only` patterns
in `tools/source-release-policy.json` control which developer files stay
out of the public package. Review the file list before sharing it.

Before packaging DevinsMovementRewrite **0.2.0**, check that
[`version.txt`](../version.txt) matches the version shown in Options and Best Times.
Both menus use `GAME_OPTIONS_VERSION_TEXT` in [`game_options.h`](../src/game/game_options.h).
The boot splash displays the number separately in the
[I4 texture](../levels/intro/made_with_hackersm64.custom.i4.png) and its
[RGBA source](../levels/intro/made_with_hackersm64.custom.rgba16.png).

### 1. Choose an output folder

Run the following commands in the same Bash terminal. Choose a new directory
outside the checkout for each release.

```sh
out="$(mktemp -d ../DevinsMovementRewrite-release.XXXXXX)"
package="DevinsMovementRewrite-0.2.0-source.zip"
echo "$out"
```

For your **first package**, run:

```sh
baseline=(--initial-package)
```

For a **later release**, use the last saved inventory. If an older ZIP was
created manually, verify any differences against that ZIP as well.
Replace the example path with the actual file:

```sh
baseline=(--previous-inventory "../previous-release/source-inventory.json")
```

### 2. Review the files

```sh
python3 tools/export_source.py --root . \
  --policy tools/source-release-policy.json \
  "${baseline[@]}" --report "$out/review.json"
```

Open `review.json`. Check `include` for personal files and `exclude` for
anything needed to build. If you supplied a previous inventory, review
`changes_from_previous` for added, removed and modified files.

Look for `"block": 0` and `"publication_blockers": 0` in the terminal. The report lists the
reason for each problem. For example, a new image needs its origin recorded
and a decision in `tools/source-release-policy.json`.
For a changed dependency, [verify the bundled files](build-dependencies.md#check-or-restore-files).
Fix the problem and repeat this step.

### 3. Create and check the ZIP

```sh
python3 tools/export_source.py --root . \
  --policy tools/source-release-policy.json \
  "${baseline[@]}" --report "$out/source-inventory.json" \
  --output "$out/$package" &&
  cmp "$out/review.json" "$out/source-inventory.json" &&
  (cd "$out" && python3 -m zipfile -t "$package" &&
   sha256sum "$package" > SHA256SUMS && sha256sum -c SHA256SUMS)
```

If `cmp` reports a difference, the package changed after review. Inspect the
changes and start again in a new directory. The exporter won’t overwrite an
existing archive.

To verify a rebuild, extract into a fresh directory and follow the [build guide](building.md).
Check both the ROM path and its SHA-1 against a build from the reviewed
checkout with the same tools and options.

Share the ZIP and `SHA256SUMS`. Keep `review.json` and `source-inventory.json`
local. The latter records file hashes and permissions for the next comparison.

The exporter still supports `.tar.gz` with an embedded `SOURCE-MANIFEST.json`
for development archives. Private checkpoints require that format. Use
`--optional-llm` only for a development package. It includes internal
documentation, tests and development tools.
