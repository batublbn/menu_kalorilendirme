#!/bin/zsh
set -e

cd "$(dirname "$0")"
xattr -dr com.apple.quarantine ".." 2>/dev/null || true

if ! command -v clang >/dev/null 2>&1 || ! command -v make >/dev/null 2>&1; then
  echo "Hata: Xcode Command Line Tools (clang ve make) kurulu degil."
  echo "Kurmak icin Terminal'de su komutu calistirin:"
  echo "  xcode-select --install"
  exit 1
fi

echo "Menu Kalori (macOS) derleniyor..."
make

echo ""
./menu_kalori "$@"
