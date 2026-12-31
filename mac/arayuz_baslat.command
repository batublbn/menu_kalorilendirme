#!/bin/zsh
set -e

cd "$(dirname "$0")"
xattr -dr com.apple.quarantine ".." 2>/dev/null || true

if ! command -v python3 >/dev/null 2>&1; then
  echo "Hata: python3 kurulu degil. Kurulumsuz surum tarayicida aciliyor..."
  open "../web/index.html"
  exit 0
fi

echo "Menü Kalori (macOS Arayüzü) başlatılıyor..."
python3 ../windows/app.py --platform macos "$@"
