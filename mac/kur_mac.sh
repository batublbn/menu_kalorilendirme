#!/bin/zsh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

echo "=================================================="
echo "  Menü Kalori — macOS Güvenli Kurulum Yardımcısı"
echo "=================================================="
echo ""

# 1. Safari/Chrome indirmelerinden kalan macOS karantina (Gatekeeper) etiketini temizle
echo "[1/3] macOS karantina ve çalıştırma izinleri düzeltiliyor..."
xattr -dr com.apple.quarantine "$REPO_DIR" 2>/dev/null || true
chmod +x "$SCRIPT_DIR/kur_mac.sh" "$SCRIPT_DIR/build_mac_app.sh" "$SCRIPT_DIR/kur_ve_calistir.command" "$SCRIPT_DIR/arayuz_baslat.command" 2>/dev/null || true

# 2. C motorunu yerel olarak derle ve ad-hoc imzala (istege bagli terminal araci)
if command -v clang >/dev/null 2>&1 && command -v make >/dev/null 2>&1; then
  echo "[2/3] Yerel C motoru (menu_kalori) derleniyor..."
  make -C "$SCRIPT_DIR"
  codesign --force --sign - "$SCRIPT_DIR/menu_kalori" 2>/dev/null || true
else
  echo "[2/3] Xcode Command Line Tools bulunamadı — terminal C motoru atlandı."
fi

# 3. Tarayıcısız bağımsız native MenuKalori.app uygulamasını derle ve ~/Applications'a kur
echo "[3/3] Tarayıcısız bağımsız MenuKalori.app derleniyor..."
bash "$SCRIPT_DIR/build_mac_app.sh"
