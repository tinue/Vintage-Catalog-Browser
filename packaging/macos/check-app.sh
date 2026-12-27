#!/bin/bash
# check-app.sh APP: fails if something in the app loads a library from outside it; else prints the oldest macOS that
# everything in it runs on, at least the one that the app names. make-dmg.sh runs it.
set -euo pipefail
app=$1
needs=$(/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' "$app/Contents/Info.plist")
bad=0
while IFS= read -r -d '' f; do
  [[ $(file -b "$f") == Mach-O* ]] || continue
  own=$(otool -D "$f" | sed 1d)   # a library's own name is in its list, and nothing loads it
  outside=$(otool -L "$f" | sed 1d | awk '{print $1}' | grep -vE '^(@|/usr/lib/|/System/)' | grep -vxF -- "$own" || true)
  [[ -z $outside ]] || { echo "${f#"$app"/} loads from outside the app: $outside" >&2; bad=1; }
  rpath=$(otool -l "$f" | awk '/LC_RPATH/{r=1} r&&$1=="path"{print $2; r=0}' | grep -vE '^@' || true)
  [[ -z $rpath ]] || { echo "${f#"$app"/} looks for libraries in $rpath" >&2; bad=1; }
  # What it loads from inside has to be there
  while IFS= read -r l; do
    [[ -z $l || -e $app/Contents/Frameworks/$l ]] || { echo "${f#"$app"/} loads $l, which is not in the app" >&2; bad=1; }
  done < <(otool -L "$f" | sed 1d | awk '{print $1}' | grep '^@' | grep -vxF -- "$own" | sed -E 's,^@(rpath|loader_path|executable_path)/,,; s,^(\.\./)*(Frameworks/)?,,')
  min=$(otool -l "$f" | awk '/LC_BUILD_VERSION/{b=1} b&&/minos/{print $2; exit}')
  needs=$(printf '%s\n%s\n' "${min:-0}" "$needs" | sort -V | tail -n 1)
done < <(find "$app/Contents" -type f -print0)
((!bad)) || exit 1
echo "$needs"
