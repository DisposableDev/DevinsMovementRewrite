#!/usr/bin/env python3
"""Validate and stage narrowly screened renderer GCC feedback; fail closed.

--record binds a validated profile to a measured baseline recipe without compiling.
Default checks/stages and optionally writes --stamp. --fallback permits ordinary
production compilation when feedback does not authenticate. --compile invokes the
actual compiler, bypassing compiler-cache wrappers only for this renderer unit.
"""

import argparse
import hashlib
import json
import os
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import time


SOURCE = "src/game/rendering_graph_node.c"
AUX = "build/renderer-feedback/rendering_graph_node"
PROFILE_FLAGS = ("-fbranch-probabilities", "-fprofile-partial-training",
                 "-Werror=missing-profile", "-Werror=coverage-mismatch", "-fno-profile-correction")
DIAGNOSTIC_FLAGS = {"-fdump-tree-profile_estimate-details", "-fdump-ipa-profile-details"}
PAIR_IGNORED = {"-o", "-MF", "-MT", "-MQ", "-dumpbase", "-dumpbase-ext"}
SINGLE_IGNORED = {"-MD", "-MMD", "-MP", "-MG"}
MACROS = ("GCC_PROFILE", "PERFORMANCE_CAPTURE", "COLLISION_PROFILING")


class GuardError(Exception):
    pass


def fail(message):
    raise GuardError(message + "; retrain and revalidate the renderer profile or restore the exact screened settings. Feedback was not applied.")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":")).encode()


def read(path, label):
    try:
        return Path(path).read_bytes()
    except OSError as error:
        fail(label + " unavailable: " + str(error))


def run(compiler, arguments, root):
    environment = dict(os.environ, CCACHE_DISABLE="1", LC_ALL="C", COLUMNS="80")
    try:
        return subprocess.run([str(compiler), *arguments], cwd=root, env=environment,
                              check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    except (OSError, subprocess.CalledProcessError) as error:
        detail = getattr(error, "stderr", b"").decode(errors="replace")[-4000:]
        fail("GCC identity/preprocessing failed: " + str(error) + " " + detail)


def compiler_identity(compiler, root):
    for variable in ("GCC_EXEC_PREFIX", "COMPILER_PATH"):
        if os.environ.get(variable):
            fail("Remove nonempty compiler-search override " + variable)
    binary = read(compiler, "Actual compiler")
    if not binary.startswith(b"\x7fELF"):
        fail("--compiler must be the actual native GCC executable, not a cache/script wrapper")
    version = run(compiler, ["-dumpfullversion"], root).stdout.decode().strip()
    triple = run(compiler, ["-dumpmachine"], root).stdout.decode().strip()
    if version != "16.2.0" or triple != "mips64-elf":
        fail("Expected GCC16.2.0 target mips64-elf; found " + version + " " + triple)
    cc1_name = run(compiler, ["-print-prog-name=cc1"], root).stdout.decode().strip()
    cc1_path = Path(cc1_name)
    if not cc1_name or not cc1_path.is_absolute():
        fail("GCC did not resolve an absolute cc1 backend path")
    backend = read(cc1_path.resolve(), "Resolved cc1 optimizer")
    if not backend.startswith(b"\x7fELF"):
        fail("Resolved cc1 is not the actual native optimizer executable")
    return {"sha256": digest(binary), "cc1_sha256": digest(backend),
            "version": version, "triple": triple}


def include_token(path, root):
    candidate = Path(path)
    resolved = (root / candidate).resolve() if not candidate.is_absolute() else candidate.resolve()
    if resolved.is_relative_to((root / "build").resolve()):
        return "-I$BUILD_INCLUDE"
    return "-I" + path


def recipe(arguments, root):
    """Preserve ordered production tokens; remove only declared mode/output deltas."""
    normalized, cpp, outputs, seen = [], [], [], []
    i = 0
    while i < len(arguments):
        arg = arguments[i]
        if arg.startswith("@"):
            fail("Response files cannot be authenticated as explicit ordered flags")
        if arg == "-B" or arg.startswith("-B"):
            fail("Compiler-search -B overrides cannot bypass the pinned cc1 backend")
        if arg in ("-E", "-S", "-M", "-MM"):
            fail("Expected a renderer -c recipe, not another GCC mode")
        if arg in PROFILE_FLAGS or arg in DIAGNOSTIC_FLAGS:
            i += 1
            continue
        if arg.startswith(("-fprofile-", "-fauto-profile")):
            fail("Unsupported profile option: " + arg)
        if arg in PAIR_IGNORED:
            if i + 1 >= len(arguments):
                fail("Missing value for " + arg)
            value = arguments[i + 1]
            seen.append((arg, value))
            if arg in ("-o", "-MF"):
                outputs.append(value)
            i += 2
            continue
        if arg in SINGLE_IGNORED:
            i += 1
            continue
        if arg == "-c":
            normalized.append(arg)
            i += 1
            continue
        if arg == "-I":
            if i + 1 >= len(arguments):
                fail("Missing include directory")
            normalized.append(include_token(arguments[i + 1], root))
            cpp.extend(arguments[i:i + 2])
            i += 2
            continue
        if arg.startswith("-I") and len(arg) > 2:
            normalized.append(include_token(arg[2:], root))
            cpp.append(arg)
            i += 1
            continue
        if arg.startswith(("-o", "-MF", "-MT", "-MQ")) and len(arg) > 2:
            prefix = next((p for p in ("-MF", "-MT", "-MQ", "-o") if arg.startswith(p)), None)
            if prefix:
                if prefix in ("-o", "-MF"):
                    outputs.append(arg[len(prefix):])
                i += 1
                continue
        candidate = Path(arg)
        source_match = (root / candidate).resolve() == (root / SOURCE).resolve() if not arg.startswith("-") else False
        if source_match:
            normalized.append("$RENDERER_SOURCE")
            cpp.append(SOURCE)  # Stable relative __FILE__ across private cwd.
            seen.append(("source", arg))
        else:
            normalized.append(arg)
            cpp.append(arg)
        i += 1
    if normalized.count("-c") != 1 or sum(key == "source" for key, _ in seen) != 1:
        fail("Expected exactly one -c and the literal renderer source")
    if [value for key, value in seen if key == "-dumpbase"] != [AUX + ".c"]:
        fail("Require portable -dumpbase " + AUX + ".c")
    if [value for key, value in seen if key == "-dumpbase-ext"] != [".c"]:
        fail("Require -dumpbase-ext .c")
    return normalized, cpp, outputs


def profile_recipe(identity):
    # Installation paths affect GCC and cc1 bytes. Keep both hashes in the local
    # stamp, but compare the compiler's target, version, specs and settings across builds.
    compiler = {k: v for k, v in identity["compiler"].items() if k not in ("sha256", "cc1_sha256")}
    return {**identity, "compiler": compiler}


def current_identity(root, compiler, arguments, profile):
    normalized, cpp, outputs = recipe(arguments, root)
    binary = read(profile, "Validated GCC profile")
    if len(binary) < 16 or binary[:8] not in (b"adcg*26B", b"gcdaB62*"):
        fail("Profile is not a nonempty GCC16.2 gcda")
    ci = compiler_identity(compiler, root)
    specs = run(compiler, ["-dumpspecs"], root).stdout
    # Host libzstd adds an optional assembler switch for compressed debug
    # sections. The screened recipes never request -gz=zstd.
    specs = specs.replace(b"%{gz=zstd:--compress-debug-sections=zstd} ", b"")
    options = run(compiler, ["-Q", "--help=target", "--help=optimizers", "-Os",
                             "-x", "c", "-S", "-o", os.devnull, os.devnull], root).stdout
    if not specs.strip() or not options.strip():
        fail("Missing GCC specs or target/optimizer settings")
    ci = {**ci, "specs_sha256": digest(specs), "options_sha256": digest(options)}
    source_bytes = read(root / SOURCE, "Renderer source")
    preprocessed = run(compiler, [*cpp, "-E", "-P"], root).stdout
    defines = run(compiler, [*cpp, "-E", "-dM"], root).stdout.decode().splitlines()
    macro_values = {}
    for line in defines:
        fields = line.split(maxsplit=2)
        if len(fields) == 3 and fields[0] == "#define" and fields[1] in MACROS:
            macro_values[fields[1]] = fields[2]
    if macro_values != {name: "0" for name in MACROS}:
        fail("Renderer effective capture/profile macros must all be literal0: " + str(macro_values))
    identity = {"schema_version": 2, "compiler": ci,
                "renderer": {"source": SOURCE, "raw_sha256": digest(source_bytes),
                             "cpp_sha256": digest(preprocessed), "effective_macros": macro_values},
                "ordered_flags": normalized,
                "profile": {"sha256": digest(binary), "bytes": len(binary),
                            "staged_relative_path": AUX + ".gcda"}}
    return identity, binary, outputs


def atomic_changed(path, content, *, mtime_ns=None):
    path = Path(path)
    if path.exists() and path.read_bytes() == content:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, prefix=path.name + ".tmp-", delete=False) as stream:
            temp = Path(stream.name)
            stream.write(content)
            stream.flush()
            os.fsync(stream.fileno())
        if mtime_ns is not None:
            os.utime(temp, ns=(mtime_ns, mtime_ns))
        os.replace(temp, path)
    finally:
        if temp is not None and temp.exists():
            temp.unlink()
    return True


def build_path(path, root):
    target = Path(path)
    target = (root / target).resolve() if not target.is_absolute() else target.resolve()
    build = (root / "build").resolve()
    if not build.is_relative_to(root) or not target.is_relative_to(build):
        fail("Staging/stamp/compile output must be inside root/build: " + str(target))
    return target


def renderer_output(arguments, root):
    """Require a sole object destination even for the Make stamp-only recipe."""
    names = []
    index = 0
    while index < len(arguments):
        arg = arguments[index]
        if arg in PAIR_IGNORED or arg == "-I":
            if index + 1 >= len(arguments):
                fail("Missing value for " + arg)
            if arg == "-o":
                names.append(arguments[index + 1])
            index += 2
            continue
        if arg.startswith("-o") and len(arg) > 2:
            names.append(arg[2:])
        index += 1
    if len(names) != 1:
        fail("Require exactly one explicit renderer -o destination")
    output = build_path(names[0], root)
    if output.suffix != ".o":
        fail("Renderer -o destination must be an object file under root/build")
    return output


def preflight_stamp_time(output, stamp_path, stamp_content):
    """Reject clock-skew before any profile/stamp mutation; never delete outputs."""
    now_ns = time.time_ns()
    if output.exists():
        if not output.is_file():
            fail("Renderer output is not a regular object file")
        if output.stat().st_mtime_ns >= now_ns:
            raise GuardError("Renderer object is future-dated or not older than the current clock: "
                             + str(output) + "; correct the clock or remove only this renderer object and retry. "
                             "Profile and signature were not staged; no unsafe fallback was used.")
    changed = stamp_path is not None and (not stamp_path.exists() or stamp_path.read_bytes() != stamp_content)
    # Assign this checked timestamp explicitly to the replacement file so a
    # filesystem clock lag cannot leave a changed stamp older than the object.
    return now_ns if changed else None


def validated_identity(root, compiler, arguments, profile, manifest_path):
    identity, profile_bytes, outputs = current_identity(root, compiler, arguments, profile)
    manifest = json.loads(read(manifest_path, "Renderer profile manifest"))
    if not isinstance(manifest, dict) or not isinstance(manifest.get("producer"), dict):
        fail("Manifest requires a producer provenance object; helper never invents training identity")
    expected = {key: value for key, value in manifest.items() if key != "producer"}
    actual = profile_recipe(identity)
    if set(expected) != set(actual):
        fail("Manifest schema/identity fields differ")
    for key in actual:
        if canonical(actual[key]) != canonical(expected[key]):
            fail("Renderer feedback " + key + " identity differs")
    missing = [flag for flag in PROFILE_FLAGS if flag not in arguments]
    if missing or any(flag in arguments for flag in ("-Wno-error", "-w", "-Wno-error=coverage-mismatch", "-Wno-error=missing-profile")):
        fail("Require all narrow feedback and strict CRC/missing-data flags: " + str(missing))
    return identity, profile_bytes, outputs


def unprofiled(root, compiler, arguments, stamp_path, compile_requested, error):
    """Use ordinary production flags without claiming authenticated feedback."""
    normalized, cpp, outputs = recipe(arguments, root)
    identity = {"mode": "unprofiled", "compiler": compiler_identity(compiler, root),
                "ordered_flags": normalized,
                "source_sha256": digest(read(root / SOURCE, "Renderer source")),
                "cpp_sha256": digest(run(compiler, [*cpp, "-E", "-P"], root).stdout)}
    output = renderer_output(arguments, root)
    stage = build_path(AUX + ".gcda", root)
    stamp_path = build_path(stamp_path, root) if stamp_path else None
    destinations = [build_path(path, root) for path in outputs]
    reserved = [stage] + ([stamp_path] if stamp_path is not None else [])
    if len(set(destinations + reserved)) != len(destinations + reserved):
        fail("Renderer object, dependency, staged profile and signature paths must be distinct")
    stamp = "unprofiled:" + digest(canonical(identity))
    content = (stamp + "\n").encode()
    stamp_time = preflight_stamp_time(output, stamp_path, content)
    changed = atomic_changed(stamp_path, content, mtime_ns=stamp_time) if stamp_path else None
    plain_arguments = []
    index = 0
    while index < len(arguments):
        arg = arguments[index]
        if arg in ("-dumpbase", "-dumpbase-ext"):
            index += 2
            continue
        if arg not in PROFILE_FLAGS and arg not in DIAGNOSTIC_FLAGS:
            plain_arguments.append(arg)
        index += 1
    reason = str(error).split(";", 1)[0]
    print("Renderer profile: using ordinary production flags without feedback (" + reason + ")",
          file=sys.stderr)
    if compile_requested:
        environment = dict(os.environ, CCACHE_DISABLE="1", LC_ALL="C")
        result = subprocess.run([str(compiler), *plain_arguments], cwd=root, env=environment,
                                shell=False, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        sys.stderr.buffer.write(result.stdout + result.stderr)
        if result.returncode:
            raise GuardError("Ordinary renderer compilation failed (exit " + str(result.returncode) + ")")
    print(json.dumps({"status": "compiled-unprofiled" if compile_requested else "validated-unprofiled",
                      "stamp": stamp, "stamp_changed": changed, "feedback_applied": False}))
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--profile", type=Path, required=True)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--record", action="store_true")
    parser.add_argument("--producer-json", type=Path, help="Parent-owned source/workload/training provenance when recording")
    parser.add_argument("--stamp", type=Path)
    parser.add_argument("--compile", action="store_true")
    parser.add_argument("--fallback", action="store_true",
                        help="Use ordinary production flags when feedback authentication fails")
    parser.add_argument("arguments", nargs=argparse.REMAINDER)
    args = parser.parse_args(argv)
    arguments = args.arguments[1:] if args.arguments[:1] == ["--"] else args.arguments
    try:
        if args.record and (args.compile or args.fallback):
            fail("--record never compiles or falls back")
        root = args.root.resolve()
        if not root.is_dir():
            fail("Source root does not exist")
        # Match shell lookup for bare toolchain names; preserve explicit paths.
        compiler_name = shutil.which(args.compiler) if not os.path.dirname(args.compiler) else args.compiler
        compiler = Path(compiler_name or args.compiler).resolve()
        if args.record:
            identity, profile_bytes, outputs = current_identity(root, compiler, arguments, args.profile)
            producer = json.loads(read(args.producer_json, "Producer provenance")) if args.producer_json else {}
            if not isinstance(producer, dict):
                fail("Producer provenance must be an explicit JSON object")
            producer["compiler_binaries"] = {k: identity["compiler"][k] for k in ("sha256", "cc1_sha256")}
            record = {**profile_recipe(identity), "producer": producer}
            changed = atomic_changed(args.manifest, json.dumps(record, indent=2, sort_keys=True).encode() + b"\n")
            print(json.dumps({"status": "recorded", "manifest_changed": changed,
                              "stamp": digest(canonical(identity))}))
            return 0
        try:
            identity, profile_bytes, outputs = validated_identity(
                root, compiler, arguments, args.profile, args.manifest)
        except (GuardError, OSError, ValueError, KeyError, TypeError) as error:
            if not args.fallback:
                raise
            return unprofiled(root, compiler, arguments, args.stamp, args.compile, error)
        stage = build_path(AUX + ".gcda", root)
        stamp_path = build_path(args.stamp, root) if args.stamp else None
        output = renderer_output(arguments, root)
        destinations = [build_path(path, root) for path in outputs]
        reserved = [stage] + ([stamp_path] if stamp_path is not None else [])
        if len(set(destinations + reserved)) != len(destinations + reserved):
            fail("Renderer object, dependency, staged profile and signature paths must be distinct")
        stamp = digest(canonical(identity))
        stamp_content = (stamp + "\n").encode()
        stamp_time = preflight_stamp_time(output, stamp_path, stamp_content)
        profile_changed = atomic_changed(stage, profile_bytes)
        stamp_changed = atomic_changed(stamp_path, stamp_content, mtime_ns=stamp_time) if stamp_path else None
        if args.compile:
            environment = dict(os.environ, CCACHE_DISABLE="1", LC_ALL="C")
            result = subprocess.run([str(compiler), *arguments], cwd=root, env=environment,
                                    shell=False, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            sys.stderr.buffer.write(result.stdout + result.stderr)
            if result.returncode:
                fail("Strict renderer feedback compilation rejected profile/settings (exit " + str(result.returncode) + ")")
        print(json.dumps({"status": "compiled" if args.compile else "validated", "stamp": stamp,
                          "profile_changed": profile_changed, "stamp_changed": stamp_changed,
                          "staged_profile": str(stage), "cache_bypass": "raw compiler; CCACHE_DISABLE=1"}))
        return 0
    except (GuardError, OSError, ValueError, KeyError, TypeError) as error:
        message = str(error)
        if not isinstance(error, GuardError):
            message += "; restore/retrain and revalidate the renderer profile; no unsafe fallback was used"
        print("Renderer profile guard: " + message, file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
