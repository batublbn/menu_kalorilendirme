# -*- coding: utf-8 -*-
"""
Menu Kalori - Windows Masaustu Uygulamasi Baslaticisi.
- Windows'ta pywebview (yerlesik Edge WebView2) ile yerel masaustu penceresi acar.
- pywebview kurulu degilse (orn. macOS gelistirme ortami) yerel tarayicida otomatik acar.
- Tamamen cevrimdisi ve ucretsizdir (ucretli API kullanmaz).
"""

import argparse
import base64
import json
import os
import shutil
import sys
import threading
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Optional

from engine import (
    Hafiza,
    csv_olustur,
    dosya_oku,
    hafiza_sozlugu_listele,
    menuyu_isle,
    xlsx_olustur,
)
from researcher import ai_durumu_al, coklu_yemek_arastir


def resource_root() -> str:
    """PyInstaller --onefile veya kaynak klasor kokunu dondurur."""
    if getattr(sys, "frozen", False) and hasattr(sys, "_MEIPASS"):
        return sys._MEIPASS  # type: ignore[attr-defined]
    return os.path.dirname(os.path.abspath(__file__))


def kullanici_menu_yolu() -> str:
    """Duzenlenebilir menu.txt konumunu belirler (Windows: %APPDATA%\\MenuKalori, macOS: ~/Library/Application Support/MenuKalori)."""
    base = resource_root()
    bundled_menu = os.path.join(base, "data", "menu.txt")
    parent_menu = os.path.abspath(os.path.join(base, "..", "menu.txt"))
    kaynak_menu = bundled_menu if os.path.exists(bundled_menu) else parent_menu

    if getattr(sys, "frozen", False):
        if sys.platform == "darwin":
            hedef_dir = os.path.join(os.path.expanduser("~"), "Library", "Application Support", "MenuKalori")
        else:
            appdata = os.environ.get("APPDATA") or os.path.expanduser("~")
            hedef_dir = os.path.join(appdata, "MenuKalori")
        os.makedirs(hedef_dir, exist_ok=True)
        hedef = os.path.join(hedef_dir, "menu.txt")
        if not os.path.exists(hedef) and os.path.exists(kaynak_menu):
            shutil.copy2(kaynak_menu, hedef)
        return hedef

    if os.path.exists(parent_menu):
        return parent_menu
    return kaynak_menu


class AppState:
    def __init__(self, menu_path: str) -> None:
        self.menu_path = menu_path
        self.lock = threading.Lock()
        self.hafiza = Hafiza()
        self.hafiza.yukle(menu_path)
        self.window = None  # pywebview penceresi varsa atanir


def handler_olustur(app_state: AppState, ui_dir: str):
    class MenuKaloriHandler(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            return  # Sessiz yerel sunucu

        def _send_json(self, payload: dict, status: int = 200) -> None:
            raw = json.dumps(payload, ensure_ascii=False).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def _send_file(self, filepath: str, content_type: str) -> None:
            if not os.path.exists(filepath):
                self.send_error(404)
                return
            with open(filepath, "rb") as f:
                raw = f.read()
            self.send_response(200)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def _read_json(self) -> dict:
            length = int(self.headers.get("Content-Length", "0"))
            raw = self.rfile.read(length) if length > 0 else b"{}"
            return json.loads(raw.decode("utf-8"))

        def do_GET(self) -> None:
            path = self.path.split("?", 1)[0]
            if path in ("/", "/index.html"):
                self._send_file(os.path.join(ui_dir, "index.html"), "text/html; charset=utf-8")
            elif path == "/styles.css":
                self._send_file(os.path.join(ui_dir, "styles.css"), "text/css; charset=utf-8")
            elif path == "/app.js":
                self._send_file(os.path.join(ui_dir, "app.js"), "application/javascript; charset=utf-8")
            elif path == "/api/dictionary":
                with app_state.lock:
                    items = hafiza_sozlugu_listele(app_state.hafiza)
                self._send_json({"items": items, "path": app_state.menu_path})
            elif path == "/api/ai-status":
                self._send_json(ai_durumu_al())
            elif path == "/api/health":
                self._send_json({"ok": True, "count": len(app_state.hafiza.kayitlar)})
            else:
                self.send_error(404)

        def do_POST(self) -> None:
            path = self.path.split("?", 1)[0]
            try:
                body = self._read_json()
            except Exception as exc:
                self._send_json({"error": f"Gecersiz istek: {exc}"}, status=400)
                return

            if path == "/api/process":
                try:
                    filename = str(body.get("filename", "menu.csv"))
                    raw_bytes = base64.b64decode(body.get("content_b64", ""))
                    standardize = bool(body.get("standardize", True))
                    threshold = float(body.get("threshold", 0.85))
                    sheet_name, grid = dosya_oku(filename, raw_bytes)
                    with app_state.lock:
                        result = menuyu_isle(
                            app_state.hafiza,
                            grid,
                            isimleri_standartlastir=standardize,
                            guven_esigi=threshold,
                        )
                    result["sheet_name"] = sheet_name
                    self._send_json(result)
                except Exception as exc:
                    self._send_json({"error": str(exc)}, status=400)
                return

            if path == "/api/dictionary/save":
                ad = str(body.get("ad", ""))
                try:
                    kalori = int(body.get("kalori", 0))
                except (TypeError, ValueError):
                    kalori = 0
                kategori = str(body.get("kategori", "ANA"))
                with app_state.lock:
                    ok, msg = app_state.hafiza.ekle_veya_guncelle(ad, kalori, kategori)
                    if ok:
                        app_state.hafiza.kaydet(app_state.menu_path)
                if ok:
                    self._send_json({"ok": True, "status": msg})
                else:
                    self._send_json({"error": msg}, status=400)
                return

            if path == "/api/dictionary/delete":
                norm_ad = str(body.get("norm_ad", ""))
                with app_state.lock:
                    ok = app_state.hafiza.sil(norm_ad)
                    if ok:
                        app_state.hafiza.kaydet(app_state.menu_path)
                self._send_json({"ok": ok})
                return

            if path == "/api/research":
                yemekler = body.get("dishes") or []
                if not isinstance(yemekler, list):
                    self._send_json({"error": "Gecersiz yemek listesi."}, status=400)
                    return
                cevrimici = bool(body.get("online", True))
                kaydet = bool(body.get("save", True))
                sonuclar = coklu_yemek_arastir([str(x) for x in yemekler], cevrimici=cevrimici)
                eklenen = 0
                if kaydet and sonuclar:
                    with app_state.lock:
                        for item in sonuclar:
                            ok, _ = app_state.hafiza.ekle_veya_guncelle(
                                item["ad"], int(item["kalori"]), item["kategori"]
                            )
                            if ok:
                                eklenen += 1
                        if eklenen > 0:
                            app_state.hafiza.kaydet(app_state.menu_path)
                self._send_json({"ok": True, "results": sonuclar, "added": eklenen})
                return

            if path in ("/api/export/xlsx", "/api/export/csv"):
                grid = body.get("grid", [])
                sheet_name = str(body.get("sheet_name", "MENU"))
                filename = str(body.get("filename", "aylik_menu_kalorili.xlsx"))
                is_xlsx = path.endswith("/xlsx")
                data = xlsx_olustur(grid, sheet_name) if is_xlsx else csv_olustur(grid)

                # Native pywebview Kaydet penceresi destegi (Windows masaustu)
                if app_state.window is not None:
                    try:
                        import webview  # type: ignore

                        file_types = (
                            ("Excel Dosyasi (*.xlsx)",)
                            if is_xlsx
                            else ("CSV Dosyasi (*.csv)",)
                        )
                        saved = app_state.window.create_file_dialog(
                            webview.SAVE_DIALOG,
                            save_filename=filename,
                            file_types=file_types,
                        )
                        target = saved[0] if isinstance(saved, (list, tuple)) and saved else saved
                        if target:
                            with open(target, "wb") as f:
                                f.write(data)
                            self._send_json({"saved_path": str(target)})
                        else:
                            self._send_json({"cancelled": True})
                        return
                    except Exception:
                        pass  # Tarayici indirmesine geri don

                ctype = (
                    "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"
                    if is_xlsx
                    else "text/csv; charset=utf-8"
                )
                self.send_response(200)
                self.send_header("Content-Type", ctype)
                self.send_header("Content-Disposition", f'attachment; filename="{filename}"')
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return

            self.send_error(404)

    return MenuKaloriHandler


def sunucuyu_baslat(app_state: AppState, ui_dir: str, port: int = 0) -> ThreadingHTTPServer:
    handler = handler_olustur(app_state, ui_dir)
    server = ThreadingHTTPServer(("127.0.0.1", port), handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server


def main(argv: Optional[list] = None) -> int:
    parser = argparse.ArgumentParser(description="Menu Kalori Masaustu Uygulamasi")
    parser.add_argument("--browser", action="store_true", help="Yerel tarayicida ac")
    parser.add_argument("--port", type=int, default=0, help="Sabit yerel port (varsayilan: otomatik)")
    parser.add_argument("--menu", type=str, default="", help="Ozel menu.txt yolu")
    parser.add_argument(
        "--platform",
        choices=["auto", "windows", "macos"],
        default="auto",
        help="Arayuz gorunumu (auto, windows, macos)",
    )
    args = parser.parse_args(argv)

    base = resource_root()
    ui_dir = os.path.join(base, "ui")
    menu_path = args.menu or kullanici_menu_yolu()

    state = AppState(menu_path)
    server = sunucuyu_baslat(state, ui_dir, port=args.port)
    actual_port = server.server_address[1]
    effective_platform = (
        "macos" if (args.platform == "auto" and sys.platform == "darwin") else args.platform
    )
    platform_q = f"?platform={effective_platform}" if effective_platform != "auto" else ""
    url = f"http://127.0.0.1:{actual_port}/{platform_q}"

    if not args.browser:
        try:
            import webview  # type: ignore

            title = (
                "Menü Kalori — macOS Masaüstü Uygulaması"
                if effective_platform == "macos"
                else "Menü Kalori — Windows Masaüstü Uygulaması"
            )
            window = webview.create_window(
                title,
                url,
                width=1280,
                height=820,
                min_size=(960, 640),
            )
            state.window = window
            webview.start()
            server.shutdown()
            return 0
        except ImportError:
            pass

    print(f"Menü Kalori yerel sunucu çalışıyor: {url}")
    print("Kapatmak için Ctrl+C tuşlarına basın.")
    webbrowser.open(url)
    try:
        threading.Event().wait()
    except KeyboardInterrupt:
        pass
    finally:
        server.shutdown()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
