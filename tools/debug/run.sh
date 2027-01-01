#!/usr/bin/env bash
# run.sh [-p PRESET] [-l LABEL] [-d DIR] [-g GAME [-r FILE]] [-w NAME] SCRIPT [SWITCH...]
#
# One debug run of the port under Wine: it plays SCRIPT (docs/debug-mode.md; examples in tests/debug/)
# with nobody at the keyboard, without a display and without waiting (ADR 0018).
#
#   -p PRESET  the build that runs (default mingw-x64)
#   -l LABEL   the run's directory is work/soak/LABEL, made anew (default: the script's name)
#   -d DIR     holds the run's INSPACE.INI and, if there are any, its saved games in GAMES, RETIRED and DEAD
#              (default: the script's directory)
#   -g GAME    the original game's files (default: the ones the build's tests read)
#   -r FILE    an INI with the section [Registration] of a registered GAME: the run's INI has the section while the
#              run plays, and nothing that stays of the run does
#   -w NAME    the Wine prefix is work/wine/NAME, made when it is not there (default debug)
#   SWITCH     more switches of the program, such as --seed 1f. With --window the run is shown on the
#              session's display, in the prefix NAME-shown; --pace 4 shows it at four times real time.
#
# The game writes its INI and its saves, so it gets copies: work/soak/LABEL holds script.txt, the tree
# that the script names, INSPACE.INI and GAMES as the run left them, start/ with both as they were, and
# run.log, state.log and record.txt. To play a run again from its record and compare the two:
#
#   tools/debug/run.sh -l again -d work/soak/LABEL/start work/soak/LABEL/record.txt
#   python3 -I tools/debug/compare_state_logs.py work/soak/LABEL/state.log work/soak/again/state.log
#
# Prints the run's result line and exits with the program's code (src/debug/result.cpp); 124 when the
# run was stopped after RUN_TIMEOUT seconds of real time (default 3600), 2 for a line this script
# cannot read.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)

fail() {
    printf 'run.sh: %s\n' "$1" >&2
    exit 2
}
usage() {
    sed -n '2,/^set /{/^set /!s/^# \{0,1\}//p;}' "${BASH_SOURCE[0]}" >&2
    exit 2
}

# The section [Registration] of an INI on standard input, or with `without` all but that.
registration() {
    awk '/^[ \t]*\[/ { inside = tolower($0) ~ /^[ \t]*\[registration\]/ } inside != (mode == "without")' mode="${1:-}"
}

preset=mingw-x64 label='' inputs='' game='' registered='' prefix=debug
while getopts p:l:d:g:r:w: option; do
    case $option in
    p) preset=$OPTARG ;;
    l) label=$OPTARG ;;
    d) inputs=$OPTARG ;;
    g) game=$OPTARG ;;
    r) registered=$OPTARG ;;
    w) prefix=$OPTARG ;;
    *) usage ;;
    esac
done
shift $((OPTIND - 1))
[ $# -ge 1 ] || usage
script=$1
shift

name=$(basename "$script")
label=${label:-${name%.*}}
inputs=${inputs:-$(dirname "$script")}
for word in "$label" "$prefix" "$preset"; do
    [[ $word =~ ^[A-Za-z0-9_][A-Za-z0-9._-]*$ ]] || fail "not a plain name: $word"
done
cache=$root/build/$preset/CMakeCache.txt
program=$root/build/$preset/src/inspace.exe
[ -f "$program" ] || fail "build the preset $preset first"
[ -f "$script" ] || fail "no such script: $script"
[ -f "$inputs/INSPACE.INI" ] || fail "no INSPACE.INI in $inputs"
[ -z "$registered" ] || grep -qi '^[[:blank:]]*\[registration\]' "$registered" || fail "no section [Registration] in $registered"
wine=$(sed -n 's/^IS_WINE:[A-Z]*=//p' "$cache")
game=$(cd "${game:-$(sed -n 's/^IS_ORIGINAL_DIR:[A-Z]*=//p' "$cache")}" 2>/dev/null && pwd) ||
    fail "the game's files are not there"

# The inputs. A relative tree lies beside the script, as the program finds it.
out=$root/work/soak/$label
work=$(mktemp -d "$root/work/soak.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir "$work/start"
cp "$script" "$work/script.txt"
cp -p "$inputs/INSPACE.INI" "$work/start/"
for saves in GAMES DEAD RETIRED; do
    [ ! -d "$inputs/$saves" ] || cp -pr "$inputs/$saves" "$work/start/"
done
cp -pr "$work/start/." "$work/"
tree=$(sed -n 's/^[[:blank:]]*set[[:blank:]]\{1,\}tree[[:blank:]]\{1,\}[A-Za-z][[:blank:]]*"\([^"]*\)".*/\1/p' "$script" | head -n 1)
case $tree in
'' | /* | [A-Za-z]:*) ;;
.. | ../* | */.. | */../*) fail "the tree lies outside the script's directory: $tree" ;;
*)
    mkdir -p "$work/$(dirname "$tree")"
    cp -prH "$(dirname "$script")/$tree" "$work/$tree"  # of a run that a soak kept it is a link
    ;;
esac
mkdir -p "$root/work/soak"
[ ! -e "$out/plan.json" ] || fail "work/soak/$label is a soak: give another name with -l"
rm -rf "$out"
mv "$work" "$out"

# Wine's side. A shown run needs a driver that draws.
export WINEPREFIX=$root/work/wine/$prefix WINEDEBUG=${WINEDEBUG:--all} WINEDLLOVERRIDES='mscoree,mshtml=d'
unset IS_TEST_BRIEFING
if [[ " $* " == *" --window "* ]]; then
    WINEPREFIX+=-shown
else
    unset DISPLAY WAYLAND_DISPLAY
    cmake "-DIS_WINE=$wine" "-DIS_PREFIX=$WINEPREFIX" -P "$root/cmake/debug-prefix.cmake"
fi

# The registration stands in the program's INI alone, and leaves it with the run.
if [ -n "$registered" ]; then
    scrub() {
        registration without <"$out/INSPACE.INI" >"$out/INSPACE.INI.new" && mv "$out/INSPACE.INI.new" "$out/INSPACE.INI"
    }
    trap scrub EXIT
    { printf '\r\n' && registration <"$registered"; } >>"$out/INSPACE.INI"
fi

code=0
timeout "${RUN_TIMEOUT:-3600}" "$wine" "$program" --game "$game" --ini "$out/INSPACE.INI" --script "$out/script.txt" \
    --state-log "$out/state.log" --record "$out/record.txt" "$@" >"$out/run.log" 2>&1 || code=$?
line=$(grep -a 'debug run: ' "$out/run.log" | tail -n 1 | tr -d '\r') || true
printf '%s: exit %s, %s\n' "$label" "$code" "${line:-the run left no result line}"
exit "$code"
