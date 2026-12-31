# -*- coding: utf-8 -*-
"""
Menu Kalori - Ucretsiz Otomatik Kalori Arastirma Motoru.
Sadece ucretsiz kaynaklari kullanir (ucretli API gerektirmez):
  1. Open Food Facts (acik besin veritabani, API anahtarsiz)
  2. Turkce Vikipedi & DuckDuckGo web aramasi (100g kcal cikarimi)
  3. Yerel Ollama (eger bilgisayarda calisiyorsa, istege bagli)
  4. Turk mutfagi bilesen tabanli cevrimdisi akilli tahmin (son care)
"""

import json
import os
import re
import statistics
import urllib.parse
import urllib.request
from typing import Dict, List, Optional, Tuple

from engine import (
    KAT_ANA,
    KAT_CORBA,
    KAT_YARDIMCI,
    bosluklari_temizle,
    kisaltmalari_ac,
    metni_normalize_et,
)

USER_AGENT = "MenuKaloriDesktop/1.0 (+https://github.com/batublbn/menu_kalorilendirme)"

# Turk mutfagi kategori tespiti icin anahtar kelimeler
_CORBA_KELIMELERI = ("corba", "corbasi", "tarhana", "ezogelin", "yayla", "mercimek", "yuvalama", "arabas")
_YARDIMCI_KELIMELERI = (
    "salata", "salatasi", "cacik", "ayran", "komposto", "hosaf", "meyve", "yogurt",
    "pilav", "pilavi", "makarna", "eriste", "spagetti", "penne", "bulgur", "kuskus",
    "borek", "boregi", "gozleme", "pide", "tatli", "tatlisi", "sutlac", "kazandibi",
    "muhallebi", "revani", "baklava", "kadayif", "helva", "helvasi", "irmik", "asure",
    "puding", "kek", "kurabiye", "tulumba", "lokma", "profiterol", "trilece", "tiramisu",
    "kisir", "piyaz", "haydari", "humus", "meze", "tursu", "ezme", "sogus", "patates kizart",
    "puresi", "pure", "patates salata", "brokoli salata", "coban", "mevsim", "akdeniz",
    "sezar", "gavurdagi", "rus salata", "amerikan salata", "mor lahana", "semizotu salata",
)

# Kategori bazli makul 100g kalori araliklari (aykiri web degerlerini elemek icin)
_KATEGORI_ARALIK = {
    KAT_CORBA: (35, 160),
    KAT_YARDIMCI: (20, 420),
    KAT_ANA: (70, 380),
}

# Cevrimdisi Turk mutfagi 100g kalori bilgi tabani (son care akilli tahmin)
_TURK_KALORI_KURALLARI: List[Tuple[Tuple[str, ...], int, str]] = [
    # Salatalar & soguklar
    (("sezar salata",), 115, KAT_YARDIMCI),
    (("rus salata", "amerikan salata", "patates salata", "makarna salata"), 135, KAT_YARDIMCI),
    (("kisir", "mercimek kofte", "humus"), 165, KAT_YARDIMCI),
    (("piyaz", "babagannus", "haydari", "tarator"), 115, KAT_YARDIMCI),
    (("salata", "salatasi", "coban", "sogus", "tursu"), 45, KAT_YARDIMCI),
    (("cacik", "ayran", "komposto", "hosaf"), 55, KAT_YARDIMCI),
    (("meyve", "elma", "armut", "portakal", "mandalina", "karpuz", "kavun", "uzum", "muz", "cilek", "kiraz"), 60, KAT_YARDIMCI),
    (("yogurt",), 65, KAT_YARDIMCI),
    # Corbalar
    (("kremali", "iskembe", "kelle", "paca", "dugun", "analikizli", "yuvalama"), 95, KAT_CORBA),
    (("corba", "corbasi", "tarhana"), 68, KAT_CORBA),
    # Tatlilar
    (("baklava", "kadayif", "sobiyet", "tulumba", "kalburabasti", "sekerpare", "revani", "lokma", "kunefe", "helva"), 315, KAT_YARDIMCI),
    (("profiterol", "tiramisu", "cheesecake", "pasta", "brownie", "ekler", "mozaik"), 275, KAT_YARDIMCI),
    (("sutlac", "kazandibi", "muhallebi", "keskul", "trilece", "puding", "magnolia", "asure", "tavukgogsu", "gullac"), 165, KAT_YARDIMCI),
    (("tatli", "kek", "kurabiye"), 240, KAT_YARDIMCI),
    # Hamur isi & pilav/makarna
    (("borek", "gozleme", "katmer", "lahmacun", "pide", "pizza", "manti", "siron"), 245, KAT_YARDIMCI),
    (("pilav", "makarna", "eriste", "spagetti", "penne", "fettuccine", "kuskus", "bulgur"), 165, KAT_YARDIMCI),
    (("patates kizart", "elma dilim"), 275, KAT_YARDIMCI),
    (("pure", "puresi"), 110, KAT_YARDIMCI),
    # Et, tavuk, balik
    (("doner", "iskender", "adana", "urfa", "kebap", "kofte", "biftek", "antrikot", "pirzola", "kavurma", "tandir", "bonfile", "ciger"), 225, KAT_ANA),
    (("etli", "kiymali", "kusbasi", "tas kebabi", "hunkar", "ormankebabi", "alinazik", "karniyarik", "musakka"), 165, KAT_ANA),
    (("tavuk", "pilic", "baget", "but", "kanat", "snitzel", "schnitzel", "nugget", "hindi", "fajita", "sote"), 175, KAT_ANA),
    (("balik", "somon", "levrek", "cupra", "hamsi", "istavrit", "palamut", "alabalik", "mezgit", "ton"), 170, KAT_ANA),
    # Bakliyat & sebze
    (("fasulye", "nohut", "barbunya", "mercimek", "bezelye"), 140, KAT_ANA),
    (("dolma", "sarma", "imambayildi"), 135, KAT_ANA),
    (("ispanak", "pirasa", "kabak", "patlican", "karnabahar", "brokoli", "bamya", "taze fasulye", "semizotu", "kereviz", "enginar", "turlu", "kapuska", "bruksel"), 95, KAT_ANA),
    (("menemen", "omlet", "yumurta", "sahanda"), 145, KAT_ANA),
]


def _tr_baslik_yap(ad: str) -> str:
    """Tamamen BUYUK HARF gelen Turkce yemek adini okunakli baslik bicimine cevirir."""
    temiz = bosluklari_temizle(ad)
    if not temiz:
        return temiz
    # Zaten karisik buyuk/kucuk harfse koru
    if any(ch.islower() for ch in temiz):
        return temiz

    kucuk_map = str.maketrans({"I": "ı", "İ": "i", "Ç": "ç", "Ğ": "ğ", "Ö": "ö", "Ş": "ş", "Ü": "ü"})
    buyuk_map = str.maketrans({"ı": "I", "i": "İ", "ç": "Ç", "ğ": "Ğ", "ö": "Ö", "ş": "Ş", "ü": "Ü"})

    kelimeler = []
    for w in temiz.split():
        low = w.translate(kucuk_map).lower()
        if low:
            ilk = low[0].translate(buyuk_map).upper()
            kelimeler.append(ilk + low[1:])
    return " ".join(kelimeler)


def kategori_tahmin_et(yemek_adi: str) -> str:
    norm = kisaltmalari_ac(metni_normalize_et(yemek_adi))
    if any(k in norm for k in _CORBA_KELIMELERI):
        return KAT_CORBA
    if any(k in norm for k in _YARDIMCI_KELIMELERI):
        return KAT_YARDIMCI
    return KAT_ANA


def cevrimdisi_kalori_tahmin_et(yemek_adi: str) -> Tuple[int, str]:
    """Turk mutfagi bilesen ve pisirme yontemi kurallariyla 100g kalori tahmini yapar."""
    norm = kisaltmalari_ac(metni_normalize_et(yemek_adi))
    kalori = 135
    kategori = kategori_tahmin_et(yemek_adi)

    for anahtarlar, baz, kat in _TURK_KALORI_KURALLARI:
        if any(k in norm for k in anahtarlar):
            kalori = baz
            kategori = kat
            break

    # Pisirme / sos duzeltmeleri (salata haric)
    if "salata" not in norm:
        if any(k in norm for k in ("kizartma", "pane", "cips")):
            kalori += 40
        if any(k in norm for k in ("kremali", "kasarli", "besamel", "tereyagli", "cevizli", "fistikli", "kaymakli")):
            kalori += 25
        if any(k in norm for k in ("zeytinyagli", "soslu")):
            kalori += 15
        if any(k in norm for k in ("haslama", "buharda", "diyet", "light")):
            kalori -= 15
    else:
        if any(k in norm for k in ("tavuklu", "ton", "peynirli", "cevizli", "avokado")):
            kalori = max(kalori, 95)

    alt, ust = _KATEGORI_ARALIK.get(kategori, (30, 400))
    kalori = max(alt, min(ust, int(round(kalori / 5.0) * 5)))
    return kalori, kategori


def _http_get_json(url: str, timeout: float = 5.0) -> Optional[dict]:
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT, "Accept": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            if resp.status != 200:
                return None
            return json.loads(resp.read().decode("utf-8", errors="replace"))
    except Exception:
        return None


def _http_get_text(url: str, timeout: float = 5.0) -> Optional[str]:
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT, "Accept-Language": "tr-TR,tr;q=0.9"})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            if resp.status != 200:
                return None
            return resp.read().decode("utf-8", errors="replace")
    except Exception:
        return None


def _open_food_facts_ara(yemek_adi: str, kategori: str, timeout: float = 5.0) -> Optional[int]:
    """Open Food Facts ucretsiz veritabaninda 100g kalori arar."""
    sorgu = kisaltmalari_ac(metni_normalize_et(yemek_adi))
    hedef_tok = [t for t in sorgu.split() if len(t) >= 3]
    if not hedef_tok:
        return None

    alt, ust = _KATEGORI_ARALIK.get(kategori, (25, 500))
    params = urllib.parse.urlencode({
        "search_terms": bosluklari_temizle(yemek_adi),
        "search_simple": "1",
        "action": "process",
        "json": "1",
        "page_size": "8",
        "fields": "product_name,product_name_tr,nutriments",
    })

    for host in ("https://tr.openfoodfacts.org", "https://world.openfoodfacts.org"):
        data = _http_get_json(f"{host}/cgi/search.pl?{params}", timeout=timeout)
        if not data or not isinstance(data.get("products"), list):
            continue

        degerler: List[float] = []
        for p in data["products"]:
            urun_adi = metni_normalize_et(str(p.get("product_name_tr") or p.get("product_name") or ""))
            if not urun_adi:
                continue
            urun_tok = set(urun_adi.split())
            eslesen = sum(1 for t in hedef_tok if t in urun_tok or t in urun_adi)
            if eslesen == 0:
                continue
            if len(hedef_tok) >= 2 and eslesen < 2:
                continue

            nut = p.get("nutriments") or {}
            kcal = nut.get("energy-kcal_100g")
            if kcal is None:
                continue
            try:
                val = float(kcal)
            except (TypeError, ValueError):
                continue
            if alt <= val <= ust:
                degerler.append(val)

        if degerler:
            return int(round(statistics.median(degerler)))
    return None


def _metinden_100g_kalori_cek(metin: str, alt: int, ust: int) -> List[int]:
    """Turkce web/vikipedi metinlerinden 100g kalori rakamlarini guvenli sekilde cikarir."""
    temiz = re.sub(r"<[^>]+>", " ", metin)
    temiz = re.sub(r"\s+", " ", temiz)
    bulunanlar: List[int] = []

    # Oncelik: '100 g / 100 gram' baglami yakinindaki kalori ifadeleri
    for m in re.finditer(r"100\s*(?:g|gr|gram)[^.\n]{0,60}?(\d{2,3})\s*(?:kcal|kalori)", temiz, flags=re.IGNORECASE):
        v = int(m.group(1))
        if alt <= v <= ust:
            bulunanlar.append(v)

    if not bulunanlar:
        for m in re.finditer(r"(\d{2,3})\s*(?:kcal|kalori)[^.\n]{0,40}?100\s*(?:g|gr|gram)", temiz, flags=re.IGNORECASE):
            v = int(m.group(1))
            if alt <= v <= ust:
                bulunanlar.append(v)

    if not bulunanlar:
        for m in re.finditer(r"\b(\d{2,3})\s*(?:kcal)\b", temiz, flags=re.IGNORECASE):
            v = int(m.group(1))
            if alt <= v <= ust:
                bulunanlar.append(v)

    return bulunanlar


def _vikipedi_ve_web_ara(yemek_adi: str, kategori: str, timeout: float = 5.0) -> Optional[Tuple[int, str]]:
    """Turkce Vikipedi API ve DuckDuckGo HTML uzerinden ucretsiz 100g kalori arar."""
    alt, ust = _KATEGORI_ARALIK.get(kategori, (25, 500))
    temiz_ad = _tr_baslik_yap(yemek_adi)

    # 1. Turkce Vikipedi arama ozetleri
    wiki_params = urllib.parse.urlencode({
        "action": "query",
        "list": "search",
        "srsearch": f"{temiz_ad} kalori 100 gram",
        "format": "json",
        "srlimit": "5",
    })
    wiki_data = _http_get_json(f"https://tr.wikipedia.org/w/api.php?{wiki_params}", timeout=timeout)
    if wiki_data:
        snippets = " ".join(
            item.get("snippet", "")
            for item in (wiki_data.get("query") or {}).get("search", [])
        )
        vals = _metinden_100g_kalori_cek(snippets, alt, ust)
        if vals:
            return int(round(statistics.median(vals))), "Vikipedi (Ücretsiz)"

    # 2. DuckDuckGo HTML aramasi (API anahtarsiz)
    ddg_q = urllib.parse.urlencode({"q": f"{temiz_ad} 100 gram kaç kalori kcal"})
    html = _http_get_text(f"https://html.duckduckgo.com/html/?{ddg_q}", timeout=timeout)
    if html:
        vals = _metinden_100g_kalori_cek(html, alt, ust)
        if vals:
            return int(round(statistics.median(vals))), "Web Araştırması (Ücretsiz)"

    return None


def _ollama_model_bul(host: str, timeout: float = 0.8) -> Optional[str]:
    """Yerel Ollama aciksa kurulu ilk modeli (veya OLLAMA_MODEL'i) otomatik bulur."""
    tercih = os.environ.get("OLLAMA_MODEL", "").strip()
    data = _http_get_json(f"{host}/api/tags", timeout=timeout)
    if not data or not isinstance(data.get("models"), list) or len(data["models"]) == 0:
        return None
    adlar = [str(m.get("name", "")).strip() for m in data["models"] if m.get("name")]
    if not adlar:
        return None
    if tercih and any(a == tercih or a.startswith(tercih + ":") for a in adlar):
        return tercih
    return adlar[0]


def _ollama_yerel_ara(yemek_adi: str, kategori: str, timeout: float = 4.0) -> Optional[int]:
    """Bilgisayarda yerel ucretsiz Ollama calisiyorsa kalori sorar (calismiyorsa hizlica atlar)."""
    host = os.environ.get("OLLAMA_HOST", "http://127.0.0.1:11434").rstrip("/")
    model = _ollama_model_bul(host, timeout=0.8)
    if not model:
        return None
    alt, ust = _KATEGORI_ARALIK.get(kategori, (25, 500))

    payload = json.dumps({
        "model": model,
        "prompt": (
            f"Turk mutfagindaki '{yemek_adi}' yemeginin 100 graminda ortalama kac kcal kalori vardir? "
            "Sadece tek bir tam sayi yaz (ornek: 145)."
        ),
        "stream": False,
    }).encode("utf-8")

    req = urllib.request.Request(
        f"{host}/api/generate",
        data=payload,
        headers={"Content-Type": "application/json", "User-Agent": USER_AGENT},
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            if resp.status != 200:
                return None
            body = json.loads(resp.read().decode("utf-8", errors="replace"))
            text = str(body.get("response", ""))
            m = re.search(r"\b(\d{2,3})\b", text)
            if m:
                v = int(m.group(1))
                if alt <= v <= ust:
                    return v
    except Exception:
        return None
    return None


def _ucretsiz_llm_ara(yemek_adi: str, kategori: str, timeout: float = 6.0) -> Optional[Tuple[int, str]]:
    """Istege bagli ucretsiz Gemini veya GitHub Models katmani tanimliysa kullanir."""
    gemini_key = os.environ.get("GEMINI_API_KEY", "").strip()
    github_tok = os.environ.get("GITHUB_TOKEN", "").strip()
    if not gemini_key and not github_tok:
        return None

    alt, ust = _KATEGORI_ARALIK.get(kategori, (25, 500))
    if gemini_key:
        url = "https://generativelanguage.googleapis.com/v1beta/openai/chat/completions"
        token = gemini_key
        model = os.environ.get("AI_MODEL", "gemini-2.0-flash")
        kaynak = f"Gemini AI ({model})"
    else:
        url = "https://models.inference.ai.azure.com/chat/completions"
        token = github_tok
        model = os.environ.get("AI_MODEL", "gpt-4o-mini")
        kaynak = f"GitHub Models ({model})"

    payload = json.dumps({
        "model": model,
        "temperature": 0,
        "messages": [{
            "role": "user",
            "content": (
                f"Turk mutfagindaki '{yemek_adi}' yemeginin 100 graminda ortalama kac kcal kalori vardir? "
                "Sadece tek bir tam sayi yaz (ornek: 145)."
            ),
        }],
    }).encode("utf-8")

    req = urllib.request.Request(
        url,
        data=payload,
        headers={
            "Content-Type": "application/json",
            "Authorization": f"Bearer {token}",
            "User-Agent": USER_AGENT,
        },
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            if resp.status != 200:
                return None
            body = json.loads(resp.read().decode("utf-8", errors="replace"))
            content = str(((body.get("choices") or [{}])[0].get("message") or {}).get("content", ""))
            m = re.search(r"\b(\d{2,3})\b", content)
            if m:
                v = int(m.group(1))
                if alt <= v <= ust:
                    return v, kaynak
    except Exception:
        return None
    return None


def ai_durumu_al() -> Dict:
    """Aktif ucretsiz AI & kalori arastirma kaynaklarini raporlar."""
    kaynaklar = ["Open Food Facts", "Türkçe Vikipedi & Web", "Akıllı Tahmin (Çevrimdışı)"]
    host = os.environ.get("OLLAMA_HOST", "http://127.0.0.1:11434").rstrip("/")
    ollama_model = _ollama_model_bul(host, timeout=0.4)
    if ollama_model:
        kaynaklar.insert(0, f"Ollama Yerel AI ({ollama_model})")
    if os.environ.get("GEMINI_API_KEY", "").strip():
        kaynaklar.insert(0, "Gemini AI (Ücretsiz Katman)")
    elif os.environ.get("GITHUB_TOKEN", "").strip():
        kaynaklar.insert(0, "GitHub Models (Ücretsiz Katman)")
    return {
        "active": True,
        "mode": " • ".join(kaynaklar),
        "ollama": ollama_model or "",
    }


def yemek_kalorisi_arastir(yemek_adi: str, cevrimici: bool = True, timeout: float = 4.5) -> Dict:
    """
    Tek bir yemegin 100g kalorisini ucretsiz kaynaklardan arastirir.
    Her zaman gecerli {ad, orijinal, kalori, kategori, kaynak} dondurur.
    """
    orijinal = bosluklari_temizle(yemek_adi)
    standart_ad = _tr_baslik_yap(orijinal)
    kategori = kategori_tahmin_et(orijinal)

    if cevrimici:
        # 1. Open Food Facts
        off_kcal = _open_food_facts_ara(orijinal, kategori, timeout=timeout)
        if off_kcal is not None:
            return {
                "orijinal": orijinal,
                "ad": standart_ad,
                "kalori": off_kcal,
                "kategori": kategori,
                "kaynak": "Open Food Facts",
            }

        # 2. Vikipedi & Web
        web_res = _vikipedi_ve_web_ara(orijinal, kategori, timeout=timeout)
        if web_res is not None:
            return {
                "orijinal": orijinal,
                "ad": standart_ad,
                "kalori": web_res[0],
                "kategori": kategori,
                "kaynak": web_res[1],
            }

        # 3. Yerel ucretsiz Ollama (eger aciksa) veya istege bagli ucretsiz LLM katmani
        ollama_kcal = _ollama_yerel_ara(orijinal, kategori, timeout=3.5)
        if ollama_kcal is not None:
            return {
                "orijinal": orijinal,
                "ad": standart_ad,
                "kalori": ollama_kcal,
                "kategori": kategori,
                "kaynak": "Ollama (Yerel AI)",
            }

        llm_res = _ucretsiz_llm_ara(orijinal, kategori, timeout=5.0)
        if llm_res is not None:
            return {
                "orijinal": orijinal,
                "ad": standart_ad,
                "kalori": llm_res[0],
                "kategori": kategori,
                "kaynak": llm_res[1],
            }

    # 4. Cevrimdisi Turk mutfagi bilesen tahmini (garantili ucretsiz yedek)
    tahmin_kcal, tahmin_kat = cevrimdisi_kalori_tahmin_et(orijinal)
    return {
        "orijinal": orijinal,
        "ad": standart_ad,
        "kalori": tahmin_kcal,
        "kategori": tahmin_kat,
        "kaynak": "Akıllı Tahmin (Çevrimdışı)",
    }


def coklu_yemek_arastir(yemek_adlari: List[str], cevrimici: bool = True) -> List[Dict]:
    """Birden fazla eksik yemegi tekil olarak arastirir."""
    gorulen = set()
    sonuclar: List[Dict] = []
    for ad in yemek_adlari:
        temiz = bosluklari_temizle(ad)
        if not temiz:
            continue
        anahtar = metni_normalize_et(temiz)
        if anahtar in gorulen:
            continue
        gorulen.add(anahtar)
        sonuclar.append(yemek_kalorisi_arastir(temiz, cevrimici=cevrimici))
    return sonuclar
