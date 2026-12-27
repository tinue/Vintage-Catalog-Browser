#!/bin/sh
# Makes the icons from the one drawing, macos/AppIcon.icon (Apple's Icon Composer; its picture is
# Assets/catalog.svg). Run by hand on a Mac with Xcode 26 or later and rsvg-convert after a change of the
# drawing; the results are committed.
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Assets.car for macOS 26 and later, AppIcon.icns for older ones
xcrun actool macos/AppIcon.icon --compile "$tmp" --app-icon AppIcon --platform macosx \
  --minimum-deployment-target 15.8 --output-partial-info-plist "$tmp/partial.plist" \
  --output-format human-readable-text --errors --warnings
cp "$tmp/Assets.car" "$tmp/AppIcon.icns" macos/
# The window's icon elsewhere: the same drawing on a rounded square of its own, without Apple's margin
{
  echo '<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">'
  echo '<rect x="16" y="16" width="992" height="992" rx="200" fill="#2c2720"/>'
  echo '<g transform="translate(72 72) scale(.859)">'
  sed -e '/^<svg/d' -e '/^<\/svg/d' macos/AppIcon.icon/Assets/catalog.svg
  echo '</g></svg>'
} > "$tmp/icon.svg"
rsvg-convert -w 256 -h 256 "$tmp/icon.svg" -o linux/vintage-catalog-browser.png
