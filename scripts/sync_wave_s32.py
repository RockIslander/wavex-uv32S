"""Copy the wave-s32 runtime files into the hosted wave-s32/ folder, or check them.

    python3 scripts/sync_wave_s32.py            copy from the wave-s32 branch
    python3 scripts/sync_wave_s32.py --check    exit 1 if wave-s32/ does not match
    python3 scripts/sync_wave_s32.py --ref fork/wave-s32

The GitHub Pages copy under wave-s32/ mirrors the runtime files of the wave-s32
branch: index.html, link.html, chirp/wavex_uv32.py and cps/ without the
developer-only README.md, serve.py and tools/.  Run this after updating the
wave-s32 branch.  CI runs --check on pushes and pull requests for wavex_scanner,
and once a day.
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TARGET = ROOT / "wave-s32"
ALWAYS = ("index.html", "link.html", "chirp/wavex_uv32.py")
CPS_EXCLUDE = {"cps/README.md", "cps/serve.py"}
CPS_EXCLUDE_PREFIXES = ("cps/tools/",)


def git(*args):
    return subprocess.run(
        ["git", "-C", str(ROOT), *args], check=True, capture_output=True
    ).stdout


def resolve_ref(ref):
    candidates = [ref]
    if not ref.startswith("refs/") and "/" not in ref:
        candidates += [f"origin/{ref}", f"fork/{ref}"]
    for candidate in candidates:
        r = subprocess.run(
            ["git", "-C", str(ROOT), "rev-parse", "--verify", "--quiet", candidate + "^{commit}"],
            capture_output=True,
        )
        if r.returncode == 0:
            return candidate
    raise ValueError(f"cannot find git ref {ref!r}; fetch the wave-s32 branch first")


def source_files(ref):
    """Return {relative path: (git mode, bytes)} for the hosted runtime files."""
    entries = {}
    for line in git("ls-tree", "-r", ref, "--", "cps").decode().splitlines():
        meta, path = line.split("\t", 1)
        mode, kind, _ = meta.split()
        if kind == "blob" and path not in CPS_EXCLUDE and not path.startswith(CPS_EXCLUDE_PREFIXES):
            entries[path] = mode
    for path in git("ls-tree", "--name-only", ref).decode().splitlines():
        if path.endswith(".html") and path not in ALWAYS:
            raise ValueError(f"new root page {path} in {ref}; add it to ALWAYS")
    for path in ALWAYS:
        lines = git("ls-tree", ref, "--", path).decode().splitlines()
        if len(lines) != 1:
            raise ValueError(f"{path} is not in {ref}")
        meta, _ = lines[0].split("\t", 1)
        mode, kind, _ = meta.split()
        if kind != "blob":
            raise ValueError(f"{path} is not a file in {ref}")
        entries[path] = mode
    return {
        path: (mode, git("show", f"{ref}:{path}"))
        for path, mode in sorted(entries.items())
    }


def target_files():
    """Return {relative path: git mode} for the files on disk under wave-s32/."""
    if not TARGET.is_dir():
        return {}
    return {
        p.relative_to(TARGET).as_posix(): "100755" if p.stat().st_mode & 0o111 else "100644"
        for p in TARGET.rglob("*") if p.is_file()
    }


def compare(source):
    problems = []
    target = target_files()
    for path in sorted(set(source) - set(target)):
        problems.append(f"missing: wave-s32/{path}")
    for path in sorted(set(target) - set(source)):
        problems.append(f"extra: wave-s32/{path}")
    for path in sorted(set(source) & set(target)):
        mode, data = source[path]
        if target[path] != mode:
            problems.append(f"mode differs: wave-s32/{path}")
        if (TARGET / path).read_bytes() != data:
            problems.append(f"differs: wave-s32/{path}")
    return problems


def prune_empty_dirs():
    if not TARGET.is_dir():
        return
    for path in sorted((p for p in TARGET.rglob("*") if p.is_dir()), key=lambda p: len(p.parts), reverse=True):
        try:
            path.rmdir()
        except OSError:
            pass


def sync(source):
    written, removed = [], []
    for path in sorted(set(target_files()) - set(source)):
        (TARGET / path).unlink()
        removed.append(path)
    prune_empty_dirs()
    for path, (mode, data) in source.items():
        dst = TARGET / path
        old = dst.read_bytes() if dst.exists() else None
        if old != data:
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(data)
            written.append(path)
        want_exec = mode == "100755"
        if dst.exists() and bool(dst.stat().st_mode & 0o111) != want_exec:
            dst.chmod(0o755 if want_exec else 0o644)
            if path not in written:
                written.append(path)
    return written, removed


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="check only; do not write files")
    ap.add_argument("--ref", default="wave-s32", help="source git branch or ref (default: wave-s32)")
    args = ap.parse_args()
    try:
        ref = resolve_ref(args.ref)
        source = source_files(ref)
        if args.check:
            problems = compare(source)
            if problems:
                print(f"wave-s32/ does not match {ref}:", file=sys.stderr)
                for p in problems:
                    print("  - " + p, file=sys.stderr)
                print("run: python3 scripts/sync_wave_s32.py", file=sys.stderr)
                return 1
            print(f"wave-s32/ matches {ref}: {len(source)} runtime files")
            return 0
        written, removed = sync(source)
        problems = compare(source)
        if problems:
            print(f"wave-s32/ is still wrong after the update:", file=sys.stderr)
            for p in problems:
                print("  - " + p, file=sys.stderr)
            return 1
        if written or removed:
            print(f"wave-s32/ updated from {ref}: {len(written)} files written, {len(removed)} removed")
        else:
            print(f"wave-s32/ already matches {ref}: {len(source)} runtime files")
    except (ValueError, OSError, subprocess.CalledProcessError) as e:
        print(f"sync_wave_s32.py: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
