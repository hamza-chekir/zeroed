#!/bin/sh
# Puts Zeroed in your app menu. In the download it uses the ready-made program; in the source it builds one first. No root needed.
set -e
cd "$(dirname "$0")"
DIR="${1:-$HOME/Applications/Zeroed}"
case "$DIR" in /*) ;; *) DIR="$PWD/$DIR" ;; esac
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
if [ -f ./zeroed ]; then
  BIN=./zeroed
else
  for t in cmake c++ git; do command -v $t >/dev/null || { echo "Please install $t first (see README.md)."; exit 1; }; done
  cmake -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build --parallel
  BIN=build/zeroed
fi
chmod +x "$BIN"
"$BIN" --selftest > /dev/null || { echo "Zeroed does not run correctly on this computer. Run $BIN --selftest to see why."; exit 1; }
mkdir -p "$DIR" "$APPS"
install -m 755 "$BIN" "$DIR/zeroed"
install -m 644 packaging/zeroed.png "$DIR/zeroed.png"
sed "s|@DIR@|$DIR|g" packaging/zeroed.desktop.in > "$APPS/zeroed.desktop"
echo "Installed in $DIR. Open Zeroed from your app menu."
