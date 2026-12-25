#!/bin/sh
# Builds the compiler for ESP32 chips and its standard library with an installed `blood`:
#   sh tools/esp32-build.sh COMPILER STORE
# COMPILER is the program to write, and STORE a folder that does not exist yet.
#
# The installed `blood` refuses the `target_rtos` intrinsic that `std` asks about FreeRTOS, so it
# builds a copy of this checkout where the answer is a plain `false`, as it is on every computer.
# The new compiler knows the intrinsic, and builds the standard library from the checkout itself.
set -eu
[ $# -eq 2 ] || { sed -n '2,4s/^# //p' "$0" >&2; exit 2; }
[ ! -e "$2" ] || { echo "$2 already exists" >&2; exit 2; }
root=$(cd "$(dirname "$0")/.." && pwd)
case $1 in /*) out=$1 ;; *) out=$PWD/$1 ;; esac
case $2 in /*) store=$2 ;; *) store=$PWD/$2 ;; esac
# Both are for the ESP32 builds that come later, not for this one.
unset BLOOD_CC BLOOD_STD_STORE
copy=$(mktemp -d)
trap 'rm -rf "$copy"' EXIT
(cd "$root" && tar cf - --exclude ./.git --exclude './.blood*' .) | (cd "$copy" && tar xf -)
grep -rl 'rtos()' "$copy/std" | while read -r f; do
    sed -e 's/ = @intrinsic("target_rtos");/ { false }/' -e '/fn std\.os\.rtos()/!s/std\.os\.rtos()/false/g' "$f" > "$f.new"
    mv "$f.new" "$f"
done
(cd "$copy" && blood build --dev blood.drive.main -o "$out")
(cd "$root" && "$out" build --std-store "$store")
