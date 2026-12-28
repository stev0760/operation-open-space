#!/usr/bin/env bash
# tidy.sh [--changed[=REF]]: clang-tidy with the checks of .clang-tidy over src/ and tests/.
#
# Every source file is read twice, as the native build and as the Windows build compile it, since
# each half of an `#ifdef _WIN32` is seen by one of them only. The compile commands are those of
# the presets `host` and `mingw-x64`: configure both first. The exit code is 1 on any finding and
# 2 when the run cannot start.
#
#   --changed        only the files that differ from origin/main (committed, uncommitted or new),
#                    and the files that include a header that differs
#   --changed=REF    the same against another commit
#
# IS_TIDY_JOBS is the number of processes (all processors but two if it is not set).
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

cross=x86_64-w64-mingw32
base=
case "${1-}" in
'') ;;
--changed) base=origin/main ;;
--changed=?*) base=${1#--changed=} ;;
*) sed -n '2,13s/^# \{0,1\}//p' "$0" >&2; exit 2 ;;
esac

fail() { echo "tidy.sh: $*" >&2; exit 2; }
for tool in clang-tidy python3 "$cross-g++"; do
    command -v "$tool" > /dev/null || fail "$tool is not installed"
done
for preset in host mingw-x64; do
    [ -f "build/$preset/compile_commands.json" ] || fail "no compile commands: run cmake --preset $preset"
done
# The checks of our own in .clang-tidy need the flag; without them the run would pass in silence.
own=(--experimental-custom-checks)
enabled=$(clang-tidy "${own[@]}" --list-checks) || fail "clang-tidy does not take .clang-tidy"
for check in custom-member-without-a-value custom-local-without-a-value \
    cppcoreguidelines-init-variables cppcoreguidelines-pro-type-member-init; do
    grep -q "^ *$check\$" <<< "$enabled" || fail "the check $check is not enabled"
done

# The Windows build is GCC's. clang gets its target and, in their order, the header directories the
# installed cross compiler names, but for the compiler's own (clang has its own of those).
windows=(--extra-arg="--target=$cross" --extra-arg=-nostdlibinc)
builtin=$(dirname "$(realpath "$("$cross-g++" -print-file-name=include)")")
while read -r dir; do
    dir=$(realpath "$dir")
    case "$dir" in "$builtin"/include | "$builtin"/include-fixed) continue ;; esac
    windows+=(--extra-arg=-idirafter --extra-arg="$dir")
done < <("$cross-g++" -E -x c++ -v /dev/null 2>&1 | sed -n '/^#include </,/^End of search/{/^ /p}')
[ ${#windows[@]} -gt 2 ] || fail "$cross-g++ names no header directory"

out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

# The files to read, one list per build.
python3 -I - "$base" "$out" << 'EOF'
import json, os, pathlib, re, subprocess, sys

base, out = sys.argv[1], pathlib.Path(sys.argv[2])
DIRS = ("src/", "tests/")


def fail(why):
    print("tidy.sh: " + why, file=sys.stderr)
    sys.exit(2)


def git(*args):
    r = subprocess.run(["git", *args], capture_output=True, text=True)
    if r.returncode:
        fail(r.stderr.strip())
    return r.stdout.splitlines()


units = {}
for preset in ("host", "mingw-x64"):
    entries = json.loads(pathlib.Path("build", preset, "compile_commands.json").read_text())
    names = {os.path.relpath(os.path.join(e["directory"], e["file"])) for e in entries}
    units[preset] = {n for n in names if n.startswith(DIRS) and n.endswith(".cpp")}
sources = {p.as_posix() for d in DIRS for p in pathlib.Path(d).rglob("*") if p.suffix in (".cpp", ".h")}
missing = sorted(s for s in sources if s.endswith(".cpp") and s not in units["host"] | units["mingw-x64"])
gone = sorted(u for u in units["host"] | units["mingw-x64"] if u not in sources)
if missing or gone:
    fail("the compile commands are not the tree's; configure the presets host and mingw-x64 again:\n  "
         + "\n  ".join(missing + gone))

wanted = sources
if base:
    changed = set(git("diff", "--name-only", base, "--")) | set(git("ls-files", "--others", "--exclude-standard"))
    if not changed & {".clang-tidy", "tools/lint/tidy.sh"}:  # else every file is read again
        # A header is known by the end of its path, as `#include "world/records.h"` names it.
        wanted = changed & sources
        includes = {s: set(re.findall(r'^\s*#\s*include\s+"(?:\.\./)*([^"]+)"', pathlib.Path(s).read_text(), re.M))
                    for s in sources}
        grown = True
        while grown:
            names = {n for h in wanted if h.endswith(".h") for n in (h, h.split("/", 1)[1], h.rsplit("/", 1)[1])}
            more = {s for s, inc in includes.items() if s not in wanted and inc & names}
            wanted |= more
            grown = bool(more)
for preset, files in units.items():
    (out / preset).write_text("".join(f + "\0" for f in sorted(files & wanted)))
EOF

# The headers whose findings count, by their absolute path: anchored at the root, since a clone may
# lie below a directory named as one of these. A test's "../tools/..." is reported as it is written.
root=$(sed 's/[][\.*^$+?(){}|]/\\&/g' <<< "$PWD")
own+=(--header-filter="^$root/(src|tests)/" --exclude-header-filter="^$root/(.*/\.\./)?(third_party|tools)/")

jobs=${IS_TIDY_JOBS:-$(($(nproc) > 3 ? $(nproc) - 2 : 1))}
status=0
analyse() {  # analyse PRESET [argument ...]: reads its list; what clang-tidy prints goes to PRESET.log
    local preset=$1; shift
    xargs -0 -r -a "$out/$preset" -P "$jobs" -n 4 \
        clang-tidy "${own[@]}" --quiet -p "build/$preset" "$@" > "$out/$preset.log" 2> "$out/$preset.err" || status=1
}
analyse host
analyse mingw-x64 "${windows[@]}"

# A finding of a header comes once per file that includes it, and in both builds: each is shown once,
# with its notes. The paths are printed relative to the repository.
python3 -I - "$out" "$status" << 'EOF' || status=1
import pathlib, re, sys

out, failed = pathlib.Path(sys.argv[1]), sys.argv[2] != "0"
here = str(pathlib.Path.cwd()) + "/"
HEAD = re.compile(r"^\S.*:\d+:\d+: (?:warning|error|fatal error): ")
seen, checks = set(), {}
for preset in ("host", "mingw-x64"):
    show = False
    for line in (out / (preset + ".log")).read_text(errors="replace").replace(here, "").splitlines():
        if HEAD.match(line):
            line = line.replace(",-warnings-as-errors]", "]")
            show = line not in seen
            if show:
                seen.add(line)
                name = re.search(r"\[([^][]*)\]$", line)
                checks[name[1] if name else "?"] = checks.get(name[1] if name else "?", 0) + 1
        if show:
            print(line)
if failed and not seen:  # a process failed and named no finding: how much was read is not known
    sys.exit(1)
count = {p: (out / p).read_bytes().count(b"\0") for p in ("host", "mingw-x64")}
files = {f for p in count for f in (out / p).read_bytes().split(b"\0") if f}
for name, n in sorted(checks.items(), key=lambda c: -c[1]):
    print(f"  {n:5} {name}")
print(f"tidy: {len(files)} files analysed ({count['host']} as the native build compiles them, "
      f"{count['mingw-x64']} as the Windows build does), {len(seen)} findings")
sys.exit(1 if seen else 0)
EOF
if [ $status -ne 0 ] && ! grep -q -E ': (warning|error|fatal error): ' "$out"/*.log; then
    # No finding, and still a process failed: what it said is the reason.
    grep -h 'clang-tidy-config' "$out"/*.log "$out"/*.err | sort -u >&2 || true
    grep -h -v -E 'warnings? generated|Processing file|clang-tidy-config|^$' "$out"/*.err | sort -u | head -20 >&2 || true
    echo "tidy.sh: clang-tidy failed" >&2
fi
exit $status
