# -*- coding: utf-8 -*-
"""
Menu Kalori - Yerel ve Ucretsiz Turkce Yemek Eslestirme & Excel/CSV Motoru.
Sadece Python standart kutuphanesini kullanir (sifir dis bagimlilik).
"""

import csv
import io
import os
import re
import unicodedata
import zipfile
from dataclasses import dataclass, asdict
from typing import Dict, List, Optional, Tuple
from xml.etree import ElementTree as ET
from xml.sax.saxutils import escape

KAT_CORBA = "CORBA"
KAT_YARDIMCI = "YARDIMCI"
KAT_ANA = "ANA"

KATEGORI_BASLIKLARI = [
    (KAT_CORBA, "=== CORBALAR ==="),
    (KAT_YARDIMCI, "=== YARDIMCI YEMEKLER ==="),
    (KAT_ANA, "=== ANA YEMEKLER ==="),
]

KISALTMALAR = {
    "sosl": "soslu",
    "yog": "yogurtlu",
    "suc": "sucuklu",
    "kiy": "kiymali",
    "zeyt": "zeytinyagli",
    "zey": "zeytinyagli",
    "tav": "tavuk",
    "fir": "firin",
    "izg": "izgara",
    "pat": "patates",
    "seb": "sebzeli",
    "mant": "mantarli",
    "kas": "kasarli",
    "terb": "terbiyeli",
    "krem": "kremali",
    "dom": "domates",
    "merc": "mercimek",
    "fas": "fasulye",
    "pil": "pilavi",
    "cor": "corbasi",
    "mak": "makarna",
}

ATLANAN_ANAHTARLAR = (
    "pazartesi", "sali", "carsamba", "persembe", "cuma", "cumartesi", "pazar",
    "ocak", "subat", "mart", "nisan", "mayis", "haziran",
    "temmuz", "agustos", "eylul", "ekim", "kasim", "aralik",
    "tarih", "gunler", "yemek listesi", "yemek menusu", "aylik menu",
    "ogle yemegi", "aksam yemegi", "kahvalti", "kalori", "toplam",
)

TR_CEVIRI = str.maketrans({
    "Ç": "c", "ç": "c",
    "Ö": "o", "ö": "o",
    "Ü": "u", "ü": "u",
    "Ğ": "g", "ğ": "g",
    "İ": "i", "I": "i", "ı": "i",
    "Ş": "s", "ş": "s",
    "Â": "a", "â": "a",
    "Î": "i", "î": "i",
    "Û": "u", "û": "u",
})

DATE_RE = re.compile(r"\d{1,2}[./]\d{2}[./]\d{4}")
KCAL_NUM_RE = re.compile(r"(\d+)\s*kcal", re.IGNORECASE)


@dataclass
class Yemek:
    ad: str
    norm_ad: str
    kalori: int
    kategori: str


@dataclass
class EslesmeSonucu:
    bulundu: bool = False
    kalori: int = -1
    kategori: str = KAT_ANA
    tur: str = "Yok"
    guven: float = 0.0
    eslesen_ad: str = ""


def bosluklari_temizle(metin: str) -> str:
    if not metin:
        return ""
    return re.sub(r"\s+", " ", metin).strip()


def metni_normalize_et(metin: str) -> str:
    if not metin:
        return ""
    # NFC normalizasyonu + birlestirici isaretleri temizleme (macOS/Excel NFD uyumu)
    s = unicodedata.normalize("NFC", metin)
    s = s.translate(TR_CEVIRI).lower()
    s = "".join(ch for ch in unicodedata.normalize("NFD", s) if unicodedata.category(ch) != "Mn")
    s = re.sub(r"[^a-z0-9]+", " ", s)
    return s.strip()


def kisaltmalari_ac(norm_metin: str) -> str:
    if not norm_metin:
        return ""
    tokens = norm_metin.split()
    return " ".join(KISALTMALAR.get(t, t) for t in tokens)


def zaten_kalori_var_mi(metin: str) -> bool:
    if not metin:
        return False
    return KCAL_NUM_RE.search(metin) is not None


def mevcut_kalori_cek(metin: str) -> int:
    m = KCAL_NUM_RE.search(metin or "")
    return int(m.group(1)) if m else 0


def tarih_veya_baslik_mi(metin: str) -> bool:
    if not metin:
        return True
    harf = sum(1 for c in metin if c.isalpha())
    rakam = sum(1 for c in metin if c.isdigit())
    ayirici = sum(1 for c in metin if c in "./-")

    if harf < 3:
        return True
    if rakam >= 2 and (ayirici >= 1 or rakam >= harf):
        return True

    norm = metni_normalize_et(metin)
    if len(norm) < 3:
        return True

    for kelime in ATLANAN_ANAHTARLAR:
        if kelime in norm:
            return True
    return False


def harf_farki_hesapla(s1: str, s2: str) -> int:
    s1 = s1[:120]
    s2 = s2[:120]
    len1, len2 = len(s1), len(s2)
    if len1 == 0:
        return len2
    if len2 == 0:
        return len1

    prev = list(range(len2 + 1))
    for i, c1 in enumerate(s1, start=1):
        curr = [i] + [0] * len2
        for j, c2 in enumerate(s2, start=1):
            cost = 0 if c1 == c2 else 1
            curr[j] = min(prev[j] + 1, curr[j - 1] + 1, prev[j - 1] + cost)
        prev = curr
    return prev[len2]


class Hafiza:
    def __init__(self) -> None:
        self.kayitlar: List[Yemek] = []

    def yukle(self, dosya_yolu: str) -> bool:
        self.kayitlar = []
        if not os.path.exists(dosya_yolu):
            return False

        aktif_kat = KAT_ANA
        with open(dosya_yolu, "r", encoding="utf-8-sig") as f:
            for ham in f:
                satir = ham.strip()
                if not satir:
                    continue
                m = re.search(r"\d", satir)
                if not m:
                    norm = metni_normalize_et(satir)
                    if "corba" in norm:
                        aktif_kat = KAT_CORBA
                    elif "yardimci" in norm:
                        aktif_kat = KAT_YARDIMCI
                    elif "ana yemek" in norm:
                        aktif_kat = KAT_ANA
                    continue

                idx = m.start()
                if idx == 0:
                    continue
                num_m = re.match(r"(\d+)", satir[idx:])
                if not num_m:
                    continue
                kalori = int(num_m.group(1))
                if kalori <= 0:
                    continue

                ad_kismi = satir[:idx].rstrip(" -:;,\t").lstrip(" -*\t")
                ad_kismi = bosluklari_temizle(ad_kismi)
                if not ad_kismi:
                    continue

                self.kayitlar.append(
                    Yemek(
                        ad=ad_kismi,
                        norm_ad=metni_normalize_et(ad_kismi),
                        kalori=kalori,
                        kategori=aktif_kat,
                    )
                )
        return True

    def kaydet(self, dosya_yolu: str) -> None:
        os.makedirs(os.path.dirname(os.path.abspath(dosya_yolu)), exist_ok=True)
        with open(dosya_yolu, "w", encoding="utf-8") as f:
            for kat, baslik in KATEGORI_BASLIKLARI:
                f.write(f"{baslik}\n")
                items = [y for y in self.kayitlar if y.kategori == kat]
                items.sort(key=lambda x: x.norm_ad)
                for y in items:
                    f.write(f"{y.ad} - {y.kalori} kcal\n")
                f.write("\n")

    def ekle_veya_guncelle(self, ad: str, kalori: int, kategori: str) -> Tuple[bool, str]:
        temiz = bosluklari_temizle(ad)
        norm = metni_normalize_et(temiz)
        if len(norm) < 2:
            return False, "Yemek adi en az 2 karakter olmali."
        if kalori <= 0 or kalori > 1500:
            return False, "Kalori 1 ile 1500 arasinda olmali."
        if kategori not in (KAT_CORBA, KAT_YARDIMCI, KAT_ANA):
            kategori = KAT_ANA

        for y in self.kayitlar:
            if y.norm_ad == norm:
                y.ad = temiz
                y.kalori = kalori
                y.kategori = kategori
                return True, "guncellendi"

        self.kayitlar.append(Yemek(ad=temiz, norm_ad=norm, kalori=kalori, kategori=kategori))
        return True, "eklendi"

    def sil(self, norm_ad: str) -> bool:
        onceki = len(self.kayitlar)
        self.kayitlar = [y for y in self.kayitlar if y.norm_ad != norm_ad]
        return len(self.kayitlar) < onceki

    def eslestir(self, hucre: str) -> EslesmeSonucu:
        h_norm = metni_normalize_et(hucre)
        if len(h_norm) < 3:
            return EslesmeSonucu()

        # 1a. Kesin tam eslesme
        for y in self.kayitlar:
            if h_norm == y.norm_ad:
                return EslesmeSonucu(True, y.kalori, y.kategori, "Tam", 1.0, y.ad)

        # 1b. "/" ile ayrilmis birincil varyant eslesmesi (orn. Siron / Tavuklu Siron -> SIRON)
        for y in self.kayitlar:
            if "/" in y.ad:
                birincil = metni_normalize_et(y.ad.split("/", 1)[0])
                if birincil and h_norm == birincil:
                    return EslesmeSonucu(True, y.kalori, y.kategori, "Tam", 0.98, y.ad)

        # 2. Kisaltma acarak tam eslesme
        h_acik = kisaltmalari_ac(h_norm)
        if h_acik != h_norm:
            for y in self.kayitlar:
                if h_acik == y.norm_ad:
                    return EslesmeSonucu(True, y.kalori, y.kategori, "Kisaltma", 0.96, y.ad)

        giris_corba = "corba" in h_acik
        h_tok = h_acik.split()

        # 3. Kelime tabanli (Jaccard + kategori korumali) en iyi eslesme
        en_iyi: Optional[Yemek] = None
        en_iyi_skor = 0.0
        en_kucuk_fark = 999

        for y in self.kayitlar:
            aday_corba = (y.kategori == KAT_CORBA) or ("corba" in y.norm_ad)
            if giris_corba != aday_corba:
                continue

            m_tok = y.norm_ad.split()
            if not m_tok:
                continue

            ortak = sum(1 for t in h_tok if t in m_tok)
            if ortak == 0:
                continue

            if len(h_tok) == 1:
                if ortak == 1 and len(m_tok) == 2:
                    diger = m_tok[1] if m_tok[0] == h_tok[0] else m_tok[0]
                    if diger in ("yemegi", "genel"):
                        skor = 0.90
                        if skor > en_iyi_skor:
                            en_iyi_skor = skor
                            en_iyi = y
                            en_kucuk_fark = harf_farki_hesapla(h_acik, y.norm_ad)
                continue

            birlesim = len(h_tok) + len(m_tok) - ortak
            jaccard = ortak / birlesim
            if ortak >= 2 and jaccard >= 0.60:
                fark = harf_farki_hesapla(h_acik, y.norm_ad)
                if jaccard > en_iyi_skor + 1e-6 or (
                    jaccard >= en_iyi_skor - 1e-6 and fark < en_kucuk_fark
                ):
                    en_iyi_skor = jaccard
                    en_iyi = y
                    en_kucuk_fark = fark

        if en_iyi is not None:
            return EslesmeSonucu(True, en_iyi.kalori, en_iyi.kategori, "Kelime", en_iyi_skor, en_iyi.ad)

        # 4. Kontrollu Levenshtein yazim hatasi duzeltmesi
        h_len = len(h_acik)
        if h_len >= 5:
            en_iyi_lev: Optional[Yemek] = None
            en_az_fark = 999
            for y in self.kayitlar:
                aday_corba = (y.kategori == KAT_CORBA) or ("corba" in y.norm_ad)
                if giris_corba != aday_corba:
                    continue
                m_len = len(y.norm_ad)
                max_len = max(h_len, m_len)
                izinli = 2 if max_len >= 8 else 1
                if abs(h_len - m_len) > izinli:
                    continue
                fark = harf_farki_hesapla(h_acik, y.norm_ad)
                if fark <= izinli and (fark / max_len) <= 0.22 and fark < en_az_fark:
                    en_az_fark = fark
                    en_iyi_lev = y

            if en_iyi_lev is not None:
                max_len = max(h_len, len(en_iyi_lev.norm_ad))
                guven = 1.0 - (en_az_fark / max_len)
                return EslesmeSonucu(
                    True, en_iyi_lev.kalori, en_iyi_lev.kategori, "Benzerlik", guven, en_iyi_lev.ad
                )

        return EslesmeSonucu()


def _col_letters_to_idx(col_str: str) -> int:
    idx = 0
    for ch in col_str:
        if ch.isalpha():
            idx = idx * 26 + (ord(ch.upper()) - ord("A") + 1)
    return idx - 1


def xlsx_oku(veri: bytes) -> Tuple[str, List[List[str]]]:
    """Saf Python stdlib ile .xlsx okur (sharedStrings ve inlineStr destekli)."""
    with zipfile.ZipFile(io.BytesIO(veri)) as z:
        ns = {"m": "http://schemas.openxmlformats.org/spreadsheetml/2006/main"}

        # Sayfa adini bul
        sheet_name = "MENU"
        if "xl/workbook.xml" in z.namelist():
            wb_root = ET.fromstring(z.read("xl/workbook.xml"))
            sheet_el = wb_root.find(".//m:sheets/m:sheet", ns)
            if sheet_el is not None and sheet_el.attrib.get("name"):
                sheet_name = sheet_el.attrib["name"]

        # Shared strings tablosu
        shared_strings: List[str] = []
        if "xl/sharedStrings.xml" in z.namelist():
            ss_root = ET.fromstring(z.read("xl/sharedStrings.xml"))
            for si in ss_root.findall("m:si", ns):
                parts = [t.text or "" for t in si.findall(".//m:t", ns)]
                shared_strings.append("".join(parts))

        # Ilk worksheet'i bul
        sheet_path = "xl/worksheets/sheet1.xml"
        if sheet_path not in z.namelist():
            candidates = sorted(n for n in z.namelist() if n.startswith("xl/worksheets/sheet") and n.endswith(".xml"))
            if not candidates:
                raise ValueError("Excel dosyasinda calisma sayfasi bulunamadi.")
            sheet_path = candidates[0]

        root = ET.fromstring(z.read(sheet_path))
        row_map: Dict[int, Dict[int, str]] = {}
        max_row = 0
        max_col = 0

        for row_el in root.findall(".//m:sheetData/m:row", ns):
            r_num = int(row_el.attrib.get("r", max_row + 1))
            max_row = max(max_row, r_num)
            col_cursor = 0
            for c_el in row_el.findall("m:c", ns):
                ref = c_el.attrib.get("r", "")
                letters = "".join(ch for ch in ref if ch.isalpha())
                c_idx = _col_letters_to_idx(letters) if letters else col_cursor
                col_cursor = c_idx + 1
                max_col = max(max_col, c_idx + 1)

                c_type = c_el.attrib.get("t", "")
                val = ""
                if c_type == "s":
                    v_el = c_el.find("m:v", ns)
                    if v_el is not None and v_el.text is not None:
                        s_idx = int(v_el.text)
                        if 0 <= s_idx < len(shared_strings):
                            val = shared_strings[s_idx]
                elif c_type == "inlineStr":
                    parts = [t.text or "" for t in c_el.findall(".//m:t", ns)]
                    val = "".join(parts)
                else:
                    v_el = c_el.find("m:v", ns)
                    if v_el is not None and v_el.text is not None:
                        val = v_el.text

                row_map.setdefault(r_num, {})[c_idx] = val

        # Bastaki tamamen bos satirlari kirpma (orijinal yapiyi koru ama bos ilk satiri sadeleştir)
        grid: List[List[str]] = []
        basladi = False
        for r in range(1, max_row + 1):
            cells = [row_map.get(r, {}).get(c, "") for c in range(max_col)]
            if not basladi and all(not x.strip() for x in cells):
                continue
            basladi = True
            grid.append(cells)

        return sheet_name, grid


def csv_oku(veri: bytes) -> Tuple[str, List[List[str]]]:
    metin = None
    for enc in ("utf-8-sig", "utf-8", "cp1254", "latin-1"):
        try:
            metin = veri.decode(enc)
            break
        except UnicodeDecodeError:
            continue
    if metin is None:
        metin = veri.decode("utf-8", errors="replace")

    ilk_satirlar = "\n".join(metin.splitlines()[:10])
    ayirici = "," if ilk_satirlar.count(",") > ilk_satirlar.count(";") else ";"

    reader = csv.reader(io.StringIO(metin), delimiter=ayirici)
    grid = [row for row in reader]
    max_col = max((len(r) for r in grid), default=0)
    for r in grid:
        if len(r) < max_col:
            r.extend([""] * (max_col - len(r)))
    return "MENU", grid


def dosya_oku(dosya_adi: str, veri: bytes) -> Tuple[str, List[List[str]]]:
    ext = os.path.splitext(dosya_adi)[1].lower()
    if ext == ".xlsx" or veri[:2] == b"PK":
        return xlsx_oku(veri)
    return csv_oku(veri)


def _gun_satiri_mi(row: List[str]) -> bool:
    tarih_sayisi = sum(1 for c in row if DATE_RE.search(c or ""))
    return tarih_sayisi >= 2


def menuyu_isle(
    hafiza: Hafiza,
    grid: List[List[str]],
    isimleri_standartlastir: bool = True,
    guven_esigi: float = 0.85,
) -> Dict:
    cikti_grid: List[List[str]] = []
    hucre_detaylari: List[List[Dict]] = []
    bulunamayanlar: List[str] = []
    inceleme_onerileri: List[Dict] = []

    ist = {
        "tam": 0,
        "kisaltma": 0,
        "kelime": 0,
        "benzerlik": 0,
        "zaten_kalorili": 0,
        "toplam_eslesen": 0,
        "bulunamayan": 0,
        "inceleme": 0,
    }

    gunler: List[Dict] = []
    aktif_gun: Dict[int, int] = {}

    def _tarih_parcala(metin: str) -> Tuple[Optional[int], Optional[int], Optional[int]]:
        m = re.search(r"(\d{1,2})[./-](\d{1,2})(?:[./-](\d{2,4}))?", metin)
        if not m:
            return None, None, None
        gun = int(m.group(1))
        ay = int(m.group(2))
        yil = int(m.group(3)) if m.group(3) else None
        if yil is not None and yil < 100:
            yil += 2000
        return (gun if 1 <= gun <= 31 else None), (ay if 1 <= ay <= 12 else None), yil

    for r_idx, row in enumerate(grid):
        is_date_row = _gun_satiri_mi(row)
        if is_date_row:
            aktif_gun = {}
            for c_idx, cell in enumerate(row):
                temiz = bosluklari_temizle(cell)
                if temiz:
                    aktif_gun[c_idx] = len(gunler)
                    g_no, g_ay, g_yil = _tarih_parcala(temiz)
                    gunler.append({
                        "tarih": temiz,
                        "gun_no": g_no,
                        "ay": g_ay,
                        "yil": g_yil,
                        "toplam_kalori": 0,
                        "yemek_sayisi": 0,
                        "yemekler": [],
                    })

        out_row: List[str] = []
        meta_row: List[Dict] = []

        for c_idx, raw_cell in enumerate(row):
            temiz = bosluklari_temizle(raw_cell)
            if not temiz:
                out_row.append("")
                meta_row.append({"tip": "bos", "metin": ""})
                continue

            if is_date_row:
                out_row.append(temiz)
                meta_row.append({"tip": "tarih", "metin": temiz})
                continue

            if zaten_kalori_var_mi(temiz):
                out_row.append(temiz)
                kal = mevcut_kalori_cek(temiz)
                ist["zaten_kalorili"] += 1
                if kal > 0 and c_idx in aktif_gun:
                    saf_ad = re.sub(r"\s*\(\s*\d+\s*kcal\s*\)\s*$", "", temiz, flags=re.IGNORECASE).strip() or temiz
                    gunler[aktif_gun[c_idx]]["toplam_kalori"] += kal
                    gunler[aktif_gun[c_idx]]["yemek_sayisi"] += 1
                    gunler[aktif_gun[c_idx]]["yemekler"].append({
                        "ad": saf_ad,
                        "kalori": kal,
                        "kategori": KAT_ANA,
                        "durum": "zaten",
                    })
                meta_row.append({"tip": "zaten", "metin": temiz, "kalori": kal})
                continue

            if tarih_veya_baslik_mi(temiz):
                out_row.append(temiz)
                meta_row.append({"tip": "baslik", "metin": temiz})
                continue

            sonuc = hafiza.eslestir(temiz)
            if sonuc.bulundu:
                if sonuc.tur == "Tam" or not isimleri_standartlastir:
                    yazilacak_ad = temiz
                else:
                    yazilacak_ad = sonuc.eslesen_ad

                final_text = f"{yazilacak_ad} ({sonuc.kalori} kcal)"
                out_row.append(final_text)

                if sonuc.tur == "Tam":
                    ist["tam"] += 1
                elif sonuc.tur == "Kisaltma":
                    ist["kisaltma"] += 1
                elif sonuc.tur == "Kelime":
                    ist["kelime"] += 1
                else:
                    ist["benzerlik"] += 1
                ist["toplam_eslesen"] += 1

                dusuk_guven = sonuc.guven < guven_esigi
                if dusuk_guven:
                    ist["inceleme"] += 1
                    inceleme_onerileri.append({
                        "satir": r_idx + 1,
                        "sutun": c_idx + 1,
                        "orijinal": temiz,
                        "eslesen": sonuc.eslesen_ad,
                        "kalori": sonuc.kalori,
                        "tur": sonuc.tur,
                        "guven": round(sonuc.guven * 100),
                    })

                if c_idx in aktif_gun:
                    gunler[aktif_gun[c_idx]]["toplam_kalori"] += sonuc.kalori
                    gunler[aktif_gun[c_idx]]["yemek_sayisi"] += 1
                    gunler[aktif_gun[c_idx]]["yemekler"].append({
                        "ad": yazilacak_ad,
                        "kalori": sonuc.kalori,
                        "kategori": sonuc.kategori,
                        "durum": "inceleme" if dusuk_guven else "eslesti",
                    })

                meta_row.append({
                    "tip": "inceleme" if dusuk_guven else "eslesti",
                    "metin": final_text,
                    "orijinal": temiz,
                    "eslesen": sonuc.eslesen_ad,
                    "kalori": sonuc.kalori,
                    "tur": sonuc.tur,
                    "guven": round(sonuc.guven * 100),
                })
            else:
                out_row.append(temiz)
                ist["bulunamayan"] += 1
                if temiz not in bulunamayanlar:
                    bulunamayanlar.append(temiz)
                if c_idx in aktif_gun:
                    gunler[aktif_gun[c_idx]]["yemekler"].append({
                        "ad": temiz,
                        "kalori": 0,
                        "kategori": "DIGER",
                        "durum": "bulunamadi",
                    })
                meta_row.append({
                    "tip": "bulunamadi",
                    "metin": temiz,
                    "orijinal": temiz,
                })

        cikti_grid.append(out_row)
        hucre_detaylari.append(meta_row)

    gunler_ozet = []
    for g in gunler:
        if g["yemek_sayisi"] > 0:
            g["ortalama"] = round(g["toplam_kalori"] / g["yemek_sayisi"])
            gunler_ozet.append(g)

    return {
        "grid": cikti_grid,
        "detaylar": hucre_detaylari,
        "istatistik": ist,
        "bulunamayanlar": bulunamayanlar,
        "inceleme_onerileri": inceleme_onerileri,
        "gunler": gunler_ozet,
    }


def _idx_to_col(idx: int) -> str:
    res = ""
    n = idx + 1
    while n > 0:
        n, rem = divmod(n - 1, 26)
        res = chr(ord("A") + rem) + res
    return res


def xlsx_olustur(grid: List[List[str]], sayfa_adi: str = "MENU") -> bytes:
    """Saf Python stdlib ile bicimlendirilmis Excel (.xlsx) uretir."""
    safe_sheet = re.sub(r"[\[\]:*?/\\]", " ", sayfa_adi).strip()[:31] or "MENU"
    max_cols = max((len(r) for r in grid), default=1)

    widths = [18] * max_cols
    for r_idx, row in enumerate(grid):
        if r_idx == 0 and sum(1 for c in row if c.strip()) == 1:
            continue
        for c_idx in range(min(len(row), max_cols)):
            v = row[c_idx].strip()
            if len(v) + 4 > widths[c_idx]:
                widths[c_idx] = min(len(v) + 4, 38)

    rows_xml: List[str] = []
    has_banner = len(grid) > 0 and sum(1 for c in grid[0] if c.strip()) == 1 and max_cols > 1

    for r_idx, row in enumerate(grid, start=1):
        is_title = (r_idx == 1 and has_banner)
        is_date_row = _gun_satiri_mi(row)
        cells_xml: List[str] = []
        for c_idx in range(max_cols):
            val = row[c_idx] if c_idx < len(row) else ""
            ref = f"{_idx_to_col(c_idx)}{r_idx}"
            if is_title and c_idx == 0:
                style = 1
            elif is_date_row and val.strip():
                style = 2
            elif val.strip():
                style = 3
            else:
                style = 0
            if val or style:
                if val:
                    cells_xml.append(
                        f'<c r="{ref}" t="inlineStr" s="{style}"><is><t>{escape(val)}</t></is></c>'
                    )
                else:
                    cells_xml.append(f'<c r="{ref}" s="{style}"/>')
        ht = ' ht="26" customHeight="1"' if is_title else (
            ' ht="22" customHeight="1"' if is_date_row else ' ht="19" customHeight="1"'
        )
        rows_xml.append(f'<row r="{r_idx}"{ht}>' + "".join(cells_xml) + "</row>")

    cols_xml = "".join(
        f'<col min="{i+1}" max="{i+1}" width="{w}" customWidth="1"/>'
        for i, w in enumerate(widths)
    )

    merge_xml = ""
    if has_banner:
        last_col = _idx_to_col(max_cols - 1)
        merge_rows = 3 if len(grid) >= 3 and all(all(not x.strip() for x in grid[k]) for k in (1, 2)) else 1
        merge_xml = f'<mergeCells count="1"><mergeCell ref="A1:{last_col}{merge_rows}"/></mergeCells>'

    sheet_xml = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'
        f"<cols>{cols_xml}</cols>"
        f'<sheetData>{"".join(rows_xml)}</sheetData>'
        f"{merge_xml}"
        "</worksheet>"
    )

    styles_xml = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">
  <fonts count="3">
    <font><sz val="11"/><name val="Calibri"/></font>
    <font><b/><sz val="14"/><name val="Calibri"/></font>
    <font><b/><sz val="11"/><name val="Calibri"/></font>
  </fonts>
  <fills count="3">
    <fill><patternFill patternType="none"/></fill>
    <fill><patternFill patternType="gray125"/></fill>
    <fill><patternFill patternType="solid"><fgColor rgb="FFB9CDE5"/><bgColor indexed="64"/></patternFill></fill>
  </fills>
  <borders count="2">
    <border><left/><right/><top/><bottom/><diagonal/></border>
    <border>
      <left style="thin"><color rgb="FFD0D7DE"/></left>
      <right style="thin"><color rgb="FFD0D7DE"/></right>
      <top style="thin"><color rgb="FFD0D7DE"/></top>
      <bottom style="thin"><color rgb="FFD0D7DE"/></bottom>
      <diagonal/>
    </border>
  </borders>
  <cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>
  <cellXfs count="4">
    <xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/>
    <xf numFmtId="0" fontId="1" fillId="0" borderId="1" xfId="0" applyFont="1" applyBorder="1" applyAlignment="1"><alignment horizontal="center" vertical="center"/></xf>
    <xf numFmtId="0" fontId="2" fillId="2" borderId="1" xfId="0" applyFont="1" applyFill="1" applyBorder="1" applyAlignment="1"><alignment horizontal="center" vertical="center"/></xf>
    <xf numFmtId="0" fontId="0" fillId="0" borderId="1" xfId="0" applyBorder="1" applyAlignment="1"><alignment vertical="center" wrapText="1"/></xf>
  </cellXfs>
</styleSheet>"""

    content_types = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>
  <Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>
  <Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>
</Types>"""

    rels_root = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>
</Relationships>"""

    workbook_xml = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
        'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
        f'<sheets><sheet name="{escape(safe_sheet)}" sheetId="1" r:id="rId1"/></sheets>'
        "</workbook>"
    )

    workbook_rels = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>
  <Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/>
</Relationships>"""

    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", content_types)
        z.writestr("_rels/.rels", rels_root)
        z.writestr("xl/workbook.xml", workbook_xml)
        z.writestr("xl/_rels/workbook.xml.rels", workbook_rels)
        z.writestr("xl/styles.xml", styles_xml)
        z.writestr("xl/worksheets/sheet1.xml", sheet_xml)
    return buf.getvalue()


def csv_olustur(grid: List[List[str]]) -> bytes:
    buf = io.StringIO()
    writer = csv.writer(buf, delimiter=";", lineterminator="\r\n")
    for row in grid:
        writer.writerow(row)
    return ("\ufeff" + buf.getvalue()).encode("utf-8")


def hafiza_sozlugu_listele(hafiza: Hafiza) -> List[Dict]:
    return [asdict(y) for y in hafiza.kayitlar]
