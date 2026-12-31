#!/bin/zsh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
VENV_DIR="$SCRIPT_DIR/.venv-mac"
APP_BUNDLE="$SCRIPT_DIR/dist/MenuKalori.app"
DMG_PATH="$SCRIPT_DIR/dist/MenuKalori-macOS.dmg"
INSTALL_DEST="$HOME/Applications/MenuKalori.app"

echo "============================================================"
echo "  Menü Kalori — Bağımsız Native macOS Uygulaması (.app)"
echo "============================================================"
echo ""

if ! command -v python3 >/dev/null 2>&1; then
  echo "Hata: python3 kurulu değil. Lütfen Python 3.9+ kurun."
  exit 1
fi

echo "[1/5] Yalıtılmış Python derleme ortamı hazırlanıyor..."
if [ ! -d "$VENV_DIR" ]; then
  python3 -m venv "$VENV_DIR"
fi
"$VENV_DIR/bin/python" -m pip install --upgrade pip >/dev/null
"$VENV_DIR/bin/python" -m pip install -r "$SCRIPT_DIR/requirements-mac.txt"

echo "[2/5] Uygulama verileri (menu.txt ve UI) paketleniyor..."
mkdir -p "$SCRIPT_DIR/data"
cp -f "$REPO_DIR/menu.txt" "$SCRIPT_DIR/data/menu.txt"

echo "[3/5] Tarayıcısız yerel macOS MenuKalori.app derleniyor..."
cd "$SCRIPT_DIR"
"$VENV_DIR/bin/python" -m PyInstaller \
  --noconfirm \
  --clean \
  --windowed \
  --onedir \
  --name "MenuKalori" \
  --icon "$SCRIPT_DIR/assets/icon.icns" \
  --osx-bundle-identifier "com.batublbn.menukalori" \
  --paths "$REPO_DIR/windows" \
  --add-data "$REPO_DIR/windows/ui:ui" \
  --add-data "$SCRIPT_DIR/data/menu.txt:data" \
  --hidden-import "engine" \
  --hidden-import "researcher" \
  "$REPO_DIR/windows/app.py"

echo "[4/5] Yerel imzalama (ad-hoc codesign) ve ~/Applications kurulumu..."
xattr -dr com.apple.quarantine "$APP_BUNDLE" 2>/dev/null || true
codesign --force --deep --sign - "$APP_BUNDLE" 2>/dev/null || true

mkdir -p "$HOME/Applications"
rm -rf "$INSTALL_DEST"
ditto "$APP_BUNDLE" "$INSTALL_DEST"
xattr -dr com.apple.quarantine "$INSTALL_DEST" 2>/dev/null || true
codesign --force --deep --sign - "$INSTALL_DEST" 2>/dev/null || true

echo "[5/5] Taşınabilir DMG paketi oluşturuluyor..."
rm -f "$DMG_PATH"
DMG_STAGE="$SCRIPT_DIR/build/dmg-stage"
rm -rf "$DMG_STAGE"
mkdir -p "$DMG_STAGE"
ditto "$APP_BUNDLE" "$DMG_STAGE/MenuKalori.app"
ln -s /Applications "$DMG_STAGE/Applications"
hdiutil create -volname "MenuKalori" -srcfolder "$DMG_STAGE" -ov -format UDZO "$DMG_PATH" >/dev/null

echo ""
echo "Tamamlandı! Bağımsız yerel macOS uygulaması hazır:"
echo "  - Kurulu Uygulama : $INSTALL_DEST"
echo "  - DMG Kurulum     : $DMG_PATH"
echo ""
echo "Açmak için: open \"$INSTALL_DEST\""
