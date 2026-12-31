#!/bin/zsh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
APP_NAME="Menü Kalori.app"
APP_DIR="$HOME/Applications/$APP_NAME"

echo "=================================================="
echo "  Menü Kalori — macOS Güvenli Kurulum Yardımcısı"
echo "=================================================="
echo ""

# 1. Safari/Chrome indirmelerinden kalan macOS karantina (Gatekeeper) etiketini temizle
echo "[1/4] macOS karantina ve çalıştırma izinleri düzeltiliyor..."
xattr -dr com.apple.quarantine "$REPO_DIR" 2>/dev/null || true
chmod +x "$SCRIPT_DIR/kur_mac.sh" "$SCRIPT_DIR/kur_ve_calistir.command" "$SCRIPT_DIR/arayuz_baslat.command" 2>/dev/null || true

# 2. C motorunu yerel olarak derle ve ad-hoc imzala (Apple Silicon / Intel uyumlu)
if command -v clang >/dev/null 2>&1 && command -v make >/dev/null 2>&1; then
  echo "[2/4] Yerel C motoru (menu_kalori) derleniyor ve imzalanıyor..."
  make -C "$SCRIPT_DIR"
  codesign --force --sign - "$SCRIPT_DIR/menu_kalori" 2>/dev/null || true
else
  echo "[2/4] Xcode Command Line Tools bulunamadı — terminal C motoru atlandı (Grafik arayüz yine çalışır)."
fi

# 3. Yerel, Gatekeeper uyarısız macOS .app paketi oluştur (~/Applications/Menü Kalori.app)
echo "[3/4] Yerel macOS uygulaması oluşturuluyor: $APP_DIR"
mkdir -p "$HOME/Applications"
rm -rf "$APP_DIR"
mkdir -p "$APP_DIR/Contents/MacOS" "$APP_DIR/Contents/Resources"

cat > "$APP_DIR/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key>
  <string>Menü Kalori</string>
  <key>CFBundleDisplayName</key>
  <string>Menü Kalori</string>
  <key>CFBundleIdentifier</key>
  <string>com.batublbn.menukalori</string>
  <key>CFBundleVersion</key>
  <string>1.0</string>
  <key>CFBundleShortVersionString</key>
  <string>1.0</string>
  <key>CFBundleExecutable</key>
  <string>launcher</string>
  <key>CFBundlePackageType</key>
  <string>APPL</string>
  <key>LSMinimumSystemVersion</key>
  <string>12.0</string>
</dict>
</plist>
EOF

cat > "$APP_DIR/Contents/MacOS/launcher" <<EOF
#!/bin/zsh
export PATH="/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:\$PATH"
REPO="$REPO_DIR"
if command -v python3 >/dev/null 2>&1 && [ -f "\$REPO/windows/app.py" ]; then
  exec python3 "\$REPO/windows/app.py" --platform macos
elif [ -f "\$REPO/web/index.html" ]; then
  open "\$REPO/web/index.html"
else
  osascript -e 'display alert "Menü Kalori" message "Uygulama dosyaları bulunamadı. Lütfen kur_mac.sh betiğini tekrar çalıştırın."'
fi
EOF

chmod +x "$APP_DIR/Contents/MacOS/launcher"
xattr -dr com.apple.quarantine "$APP_DIR" 2>/dev/null || true
codesign --force --deep --sign - "$APP_DIR" 2>/dev/null || true

echo "[4/4] Kurulum tamamlandı!"
echo ""
echo "Uygulamayı şu yollarla güvenlik uyarısı olmadan açabilirsiniz:"
echo "  1. Finder -> Uygulamalarım ($APP_DIR) -> Menü Kalori"
echo "  2. Spotlight (Cmd+Space) -> 'Menü Kalori'"
echo "  3. Terminal -> open \"$APP_DIR\""
echo ""
