# -*- coding: utf-8 -*-
"""
Tek dosyalik cevrimdisi web uygulamasini (web/index.html) olusturur.
menu.txt guncellendiginde bu betigi yeniden calistirmaniz yeterlidir.
"""

import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(REPO, "windows"))

from engine import Hafiza, hafiza_sozlugu_listele  # noqa: E402


def build():
    hafiza = Hafiza()
    menu_path = os.path.join(REPO, "menu.txt")
    if not hafiza.yukle(menu_path):
        raise RuntimeError(f"menu.txt bulunamadi: {menu_path}")

    items_json = json.dumps(hafiza_sozlugu_listele(hafiza), ensure_ascii=False)

    with open(os.path.join(REPO, "windows", "ui", "index.html"), "r", encoding="utf-8") as f:
        html = f.read()
    with open(os.path.join(REPO, "windows", "ui", "styles.css"), "r", encoding="utf-8") as f:
        css = f.read()
    with open(os.path.join(HERE, "engine.js"), "r", encoding="utf-8") as f:
        engine_js = f.read()
    with open(os.path.join(REPO, "windows", "ui", "app.js"), "r", encoding="utf-8") as f:
        app_js = f.read()

    # Script etiketleri icinde </script> kacisi
    safe_items = items_json.replace("</", "<\\/")
    safe_engine = engine_js.replace("</script>", "<\\/script>")
    safe_app = app_js.replace("</script>", "<\\/script>")

    html = html.replace(
        "<title>Menü Kalori — Windows Masaüstü Uygulaması</title>",
        "<title>Menü Kalori — Çevrimdışı Web Uygulaması</title>",
    )
    html = html.replace(
        '<link rel="stylesheet" href="/styles.css" />',
        f"<style>\n{css}\n</style>",
    )
    html = html.replace(
        '<script src="/app.js"></script>',
        f"<script>window.__DEFAULT_MENU__ = {safe_items};</script>\n"
        f"<script>\n{safe_engine}\n</script>\n"
        f"<script>\n{safe_app}\n</script>",
    )

    out_path = os.path.join(HERE, "index.html")
    with open(out_path, "w", encoding="utf-8") as f:
        f.write(html)
    print(f"Olusturuldu: {out_path} ({os.path.getsize(out_path):,} bayt, {len(hafiza.kayitlar)} yemek)")


if __name__ == "__main__":
    build()
