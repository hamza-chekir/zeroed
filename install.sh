#!/bin/sh
# Builds Zeroed and puts it in your app menu. No root needed.
set -e
cd "$(dirname "$0")"
DIR="${1:-$HOME/Applications/Zeroed}"
for t in cmake c++; do command -v $t >/dev/null || { echo "Please install $t first (see README.md)."; exit 1; }; done
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/zeroed --selftest | tail -n 1
mkdir -p "$DIR" "$HOME/.local/share/applications"
install -m 755 build/zeroed "$DIR/zeroed"
install -m 644 packaging/zeroed.png "$DIR/zeroed.png"
sed "s|@DIR@|$DIR|g" packaging/zeroed.desktop.in > "$HOME/.local/share/applications/zeroed.desktop"
echo "Installed in $DIR. Open Zeroed from your app menu."
