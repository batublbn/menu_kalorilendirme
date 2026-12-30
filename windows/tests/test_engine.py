# -*- coding: utf-8 -*-
import base64
import json
import os
import sys
import tempfile
import unittest
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
REPO = os.path.abspath(os.path.join(ROOT, ".."))
sys.path.insert(0, ROOT)

from app import AppState, sunucuyu_baslat  # noqa: E402
from researcher import (  # noqa: E402
    _metinden_100g_kalori_cek,
    coklu_yemek_arastir,
    yemek_kalorisi_arastir,
)
from engine import (  # noqa: E402
    Hafiza,
    csv_olustur,
    dosya_oku,
    menuyu_isle,
    metni_normalize_et,
    xlsx_oku,
    xlsx_olustur,
)


class TestMenuKaloriDesktop(unittest.TestCase):
    def setUp(self):
        self.menu_path = os.path.join(REPO, "menu.txt")
        self.hafiza = Hafiza()
        self.assertTrue(self.hafiza.yukle(self.menu_path))

    def test_turkish_matching_rules(self):
        self.assertEqual(metni_normalize_et("I\u0307ZGARA KO\u0308FTE"), "izgara kofte")

        nohut = self.hafiza.eslestir("NOHUT")
        self.assertTrue(nohut.bulundu)
        self.assertEqual(nohut.eslesen_ad, "Nohut Yemeği")
        self.assertEqual(nohut.kalori, 150)

        sucuklu = self.hafiza.eslestir("SUC.KURU FASÜLYE")
        self.assertTrue(sucuklu.bulundu)
        self.assertEqual(sucuklu.kalori, 160)

        siron = self.hafiza.eslestir("SİRON")
        self.assertTrue(siron.bulundu)
        self.assertEqual(siron.kalori, 225)

        salata = self.hafiza.eslestir("KARIŞIK SALATA")
        self.assertFalse(salata.bulundu)

    def test_xlsx_and_csv_roundtrip(self):
        ham_csv = (
            "01.07.2026 ÇARŞAMBA;02.07.2026 PERŞEMBE\n"
            "MERCİMEK ÇORBASI;NOHUT\n"
            "SUC.KURU FASÜLYE;YOĞ. ISPANAK\n"
            "KARNIYARIK/İMAMBAYILDI;FIRIN BAGET\n"
        ).encode("utf-8")
        _, grid = dosya_oku("ornek_menu.csv", ham_csv)
        sonuc = menuyu_isle(self.hafiza, grid)

        self.assertEqual(sonuc["istatistik"]["bulunamayan"], 0)
        self.assertEqual(sonuc["istatistik"]["toplam_eslesen"], 6)
        self.assertEqual(len(sonuc["gunler"]), 2)
        self.assertEqual(sonuc["gunler"][0]["gun_no"], 1)
        self.assertEqual(len(sonuc["gunler"][0]["yemekler"]), 3)
        self.assertEqual(sonuc["gunler"][1]["gun_no"], 2)
        self.assertEqual(sonuc["gunler"][1]["yemekler"][0]["ad"], "Nohut Yemeği")

        # XLSX uret ve geri oku
        xlsx_bytes = xlsx_olustur(sonuc["grid"], "TEST MENU")
        sayfa, geri_grid = xlsx_oku(xlsx_bytes)
        self.assertEqual(sayfa, "TEST MENU")
        self.assertEqual(len(geri_grid), len(sonuc["grid"]))

        # Zaten kalorili XLSX tekrar islendiginde cift kalori eklenmemeli
        tekrar = menuyu_isle(self.hafiza, geri_grid)
        self.assertEqual(tekrar["istatistik"]["zaten_kalorili"], 6)
        self.assertEqual(tekrar["istatistik"]["toplam_eslesen"], 0)

        # CSV uretimi UTF-8 BOM icermeli
        csv_bytes = csv_olustur(sonuc["grid"])
        self.assertTrue(csv_bytes.startswith(b"\xef\xbb\xbf"))

    def test_dictionary_crud_and_persistence(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            tmp_menu = os.path.join(tmpdir, "menu.txt")
            self.hafiza.kaydet(tmp_menu)

            state = AppState(tmp_menu)
            baslangic_sayi = len(state.hafiza.kayitlar)
            self.assertGreater(baslangic_sayi, 200)

            # Yeni yemek ekle ve kaydet
            ok, durum = state.hafiza.ekle_veya_guncelle("Özel Test Yemeği", 199, "ANA")
            self.assertTrue(ok)
            self.assertEqual(durum, "eklendi")
            state.hafiza.kaydet(tmp_menu)

            # Diskten yeniden yukle ve eslestir
            yeni = Hafiza()
            self.assertTrue(yeni.yukle(tmp_menu))
            self.assertEqual(len(yeni.kayitlar), baslangic_sayi + 1)

            csv_sample = "01.07.2025 ÇARŞAMBA;02.07.2025 PERŞEMBE\nNOHUT;Özel Test Yemeği\n".encode("utf-8")
            _, grid = dosya_oku("ornek.csv", csv_sample)
            sonuc = menuyu_isle(yeni, grid)
            self.assertEqual(sonuc["istatistik"]["toplam_eslesen"], 2)
            self.assertEqual(sonuc["istatistik"]["bulunamayan"], 0)

            # Silme ve kaydetme
            silindi = yeni.sil(metni_normalize_et("Özel Test Yemeği"))
            self.assertTrue(silindi)
            yeni.kaydet(tmp_menu)
            son = Hafiza()
            son.yukle(tmp_menu)
            self.assertEqual(len(son.kayitlar), baslangic_sayi)

    def test_calorie_researcher_offline_and_text_extraction(self):
        # 100g metin cikarimi testi
        vals = _metinden_100g_kalori_cek("Karisik salata 100 gram icin 45 kcal enerji icerir.", 20, 400)
        self.assertEqual(vals, [45])

        # Cevrimdisi bilesen tahmini + standart Turkce baslik + kategori tespiti
        r1 = yemek_kalorisi_arastir("KARIŞIK SALATA", cevrimici=False)
        self.assertEqual(r1["ad"], "Karışık Salata")
        self.assertEqual(r1["kategori"], "YARDIMCI")
        self.assertTrue(30 <= r1["kalori"] <= 90)

        r2 = yemek_kalorisi_arastir("KREMALI MANTAR ÇORBASI", cevrimici=False)
        self.assertEqual(r2["kategori"], "CORBA")
        self.assertTrue(50 <= r2["kalori"] <= 140)

        # Coklu arastirma + mukerrer filtreleme
        coklu = coklu_yemek_arastir(["KARIŞIK SALATA", "karışık salata", "PEYNİRLİ GÖZLEME"], cevrimici=False)
        self.assertEqual(len(coklu), 2)
        self.assertEqual(coklu[1]["kategori"], "YARDIMCI")
        self.assertGreater(coklu[1]["kalori"], 180)


if __name__ == "__main__":
    unittest.main()
