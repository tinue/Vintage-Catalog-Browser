#!/bin/bash
# Builds the app for release and packs it into build/release/dmg/Vintage-Catalog-Browser-mac-aarch64.dmg: with Qt
# inside, signed with the Developer ID, notarized and stapled. ReleaseIt runs it (release.yaml).
#
#   packaging/macos/make-dmg.sh                 # the DMG
#   packaging/macos/make-dmg.sh --install       # and its app into /Applications
#   packaging/macos/make-dmg.sh --no-notarize   # signed only, to try the packaging
#
# Needs CMake, Ninja and Qt with macdeployqt, a "Developer ID Application" identity in the keychain
# ($SIGN_IDENTITY names another) and the notary credentials, stored once with
# `xcrun notarytool store-credentials notarytool` ($NOTARYTOOL_PROFILE names another profile).
set -euo pipefail
cd "$(dirname "$0")/../.."

install=0 notarize=1
for a in "$@"; do
  case $a in
    --install) install=1 ;;
    --no-notarize) notarize=0 ;;
    *) echo "usage: make-dmg.sh [--install] [--no-notarize]" >&2; exit 2 ;;
  esac
done
if ((install && !notarize)); then echo "make-dmg.sh: only a notarized app is installed" >&2; exit 2; fi

name=Vintage-Catalog-Browser
tree=build/release
stage=$tree/stage          # what the DMG holds
app=$stage/$name.app
dmg=$tree/dmg/$name-mac-aarch64.dmg
profile=${NOTARYTOOL_PROFILE:-notarytool}
identity=${SIGN_IDENTITY:-$(security find-identity -v -p codesigning | sed -n 's/.*"\(Developer ID Application:.*\)"/\1/p' | head -n 1)}
[[ -n $identity ]] || { echo "make-dmg.sh: no Developer ID Application identity in the keychain" >&2; exit 1; }

# notarize FILE: sends it to Apple and waits; the log if it is refused
notarize() {
  local out id
  out=$(xcrun notarytool submit "$1" --keychain-profile "$profile" --wait 2>&1) || true
  echo "$out"
  if ! grep -q '^ *status: Accepted' <<<"$out"; then
    id=$(sed -n 's/^ *id: //p' <<<"$out" | head -n 1)
    [[ -z $id ]] || xcrun notarytool log "$id" --keychain-profile "$profile" || true
    echo "make-dmg.sh: $1 was not notarized" >&2
    return 1
  fi
}
# staple FILE: Apple's server drops a connection now and then
staple() {
  local i
  for i in 1 2 3; do
    if xcrun stapler staple "$1"; then return 0; fi
    ((i == 3)) || sleep 20
  done
  return 1
}

echo "== Build"
cmake -S . -B $tree -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build $tree --target $name
rm -rf $stage $tree/dmg
mkdir -p $stage $tree/dmg
ditto $tree/$name.app $app

echo "== Qt into the app"
macdeployqt $app -verbose=1
# The virtual keyboard, which macdeployqt always adds (with Homebrew's Qt it says that it can't resolve its
# libraries), and the Qt Quick that only it needs
rm -rf $app/Contents/PlugIns/platforminputcontexts \
  $app/Contents/Frameworks/Qt{VirtualKeyboard,Qml,Quick}*.framework
# The program and some libraries still look in Homebrew's folders
find $app/Contents \( -name '*.dylib' -o -path '*/MacOS/*' \) -type f -print0 | while IFS= read -r -d '' f; do
  otool -l "$f" | awk '/LC_RPATH/{r=1} r&&$1=="path"{print $2; r=0}' | { grep '^/' || true; } |
    while IFS= read -r p; do install_name_tool -delete_rpath "$p" "$f" 2>/dev/null; done
done
[[ -f $app/Contents/PlugIns/imageformats/libqsvg.dylib ]] || { echo "make-dmg.sh: the app has no plugin for SVG" >&2; exit 1; }
# Homebrew builds its libraries for the macOS of this Mac: the app has to say so, or it is offered to older ones and
# does not start there. Qt's own builds run on older ones.
needs=$(packaging/macos/check-app.sh $app)
/usr/libexec/PlistBuddy -c "Set :LSMinimumSystemVersion $needs" $app/Contents/Info.plist
echo "Runs on macOS $needs and later"

echo "== Sign as $identity"
sign=(codesign --force --timestamp --options runtime --sign "$identity")
# From the inside out: libraries and plugins, frameworks, then the app
find $app/Contents -name '*.dylib' -type f -print0 | xargs -0 -n 4 -P 6 "${sign[@]}"
find $app/Contents/Frameworks -maxdepth 1 -name '*.framework' -print0 | xargs -0 -n 2 -P 6 "${sign[@]}"
"${sign[@]}" $app
codesign --verify --deep --strict $app

echo "== DMG"
ln -s /Applications $stage/Applications
hdiutil create -quiet -volname "Vintage Catalog Browser" -srcfolder $stage -ov -format UDZO $dmg
codesign --force --timestamp --sign "$identity" $dmg
if ((notarize)); then
  echo "== Notarize"
  notarize $dmg
  staple $dmg
  staple $app   # Apple's ticket is for what the DMG holds, too
  spctl --assess --type execute --verbose $app
fi
echo "Made $dmg"

if ((install)); then
  id=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' $app/Contents/Info.plist)
  running() { [[ $(osascript -e "application id \"$id\" is running" 2>/dev/null) == true ]]; }
  # It may have changes that are not saved: ask the user to quit it, rather than quit it here.
  if running; then
    echo "make-dmg.sh: $name is running; quit it, then install it from $dmg or run this again" >&2
    exit 1
  fi
  new=/Applications/.$name.app.new
  rm -rf "$new"
  ditto $app "$new"
  rm -rf "/Applications/$name.app"
  mv "$new" "/Applications/$name.app"
  echo "Installed /Applications/$name.app"
fi
