#!/bin/zsh
set -e

cd "$(dirname "$0")"

if ! command -v python3 >/dev/null 2>&1; then
  echo "Hata: python3 kurulu degil."
  exit 1
fi

echo "Menü Kalori (macOS Arayüzü) başlatılıyor..."
python3 ../windows/app.py --platform macos "$@"
