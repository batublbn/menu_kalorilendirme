#include "menu_kalori.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int toplam_test = 0;
static int basarisiz_test = 0;

#define ASSERT_TRUE(kosul, mesaj) do { \
    toplam_test++; \
    if (!(kosul)) { \
        printf("[BASARISIZ] %s (satir %d)\n", mesaj, __LINE__); \
        basarisiz_test++; \
    } \
} while (0)

#define ASSERT_EQ_INT(beklenen, gercek, mesaj) do { \
    toplam_test++; \
    if ((beklenen) != (gercek)) { \
        printf("[BASARISIZ] %s: beklenen=%d, gercek=%d (satir %d)\n", \
               mesaj, (beklenen), (gercek), __LINE__); \
        basarisiz_test++; \
    } \
} while (0)

#define ASSERT_EQ_STR(beklenen, gercek, mesaj) do { \
    toplam_test++; \
    if (strcmp((beklenen), (gercek)) != 0) { \
        printf("[BASARISIZ] %s: beklenen='%s', gercek='%s' (satir %d)\n", \
               mesaj, (beklenen), (gercek), __LINE__); \
        basarisiz_test++; \
    } \
} while (0)

static void test_normalizasyon(void) {
    char buf[256];

    bosluklari_temizle("  SU   BÖREĞİ  ", buf, sizeof(buf));
    ASSERT_EQ_STR("SU BÖREĞİ", buf, "Bosluk temizleme");

    metni_normalize_et("KARNIYARIK/İMAMBAYILDI", buf, sizeof(buf));
    ASSERT_EQ_STR("karniyarik imambayildi", buf, "Noktalama ve Turkce normalizasyon");

    /* macOS NFD ayristirilmis I + U+0307 (0xCC 0x87) testi */
    const char nfd_izgara[] = "I\xCC\x87ZGARA KO\xCC\x88" "FTE";
    metni_normalize_et(nfd_izgara, buf, sizeof(buf));
    ASSERT_EQ_STR("izgara kofte", buf, "macOS NFD kombinasyon karakter temizligi");

    char acik[256];
    metni_normalize_et("SUC.KURU FASÜLYE", buf, sizeof(buf));
    kisaltmalari_ac(buf, acik, sizeof(acik));
    ASSERT_EQ_STR("sucuklu kuru fasulye", acik, "SUC. kisaltma acilimi");

    metni_normalize_et("YOĞ. ISPANAK", buf, sizeof(buf));
    kisaltmalari_ac(buf, acik, sizeof(acik));
    ASSERT_EQ_STR("yogurtlu ispanak", acik, "YOG. kisaltma acilimi");

    ASSERT_TRUE(zaten_kalori_var_mi("MERCİMEK ÇORBASI (65 kcal)"), "Zaten kalorili hucre tespiti");
    ASSERT_TRUE(!zaten_kalori_var_mi("MERCİMEK ÇORBASI"), "Kalorisiz hucre tespiti");
    ASSERT_TRUE(tarih_veya_baslik_mi("ANKARA YEMEK MENÜSÜ ( TEMMUZ 2026 )"), "Baslik tespiti");
    ASSERT_TRUE(tarih_veya_baslik_mi("01.07.2025 ÇARŞAMBA"), "Tarih tespiti");
    ASSERT_TRUE(!tarih_veya_baslik_mi("NOHUT"), "Yemek adi tarih/baslik degildir");
}

static const char *varsayilan_menu_yolu(void) {
    return (access("menu.txt", R_OK) == 0) ? "menu.txt" : "../menu.txt";
}

static void test_eslestirme_motoru(void) {
    Hafiza h;
    ASSERT_TRUE(hafizayi_yukle(&h, varsayilan_menu_yolu()), "menu.txt yukleme");
    ASSERT_TRUE(h.boyut > 200, "menu.txt icinde 200+ yemek olmali");

    /* 1. Nohut kesinlikle Nohutlu Yogurt Corbasi OLMAMALI, Nohut Yemegi (150 kcal) OLMALI */
    EslesmeSonucu s = yerel_hafizada_eslestir(&h, "NOHUT");
    ASSERT_TRUE(s.bulundu, "NOHUT bulunmali");
    ASSERT_EQ_STR("Nohut Yemeği", s.eslesen_ad, "NOHUT -> Nohut Yemegi (corba degil!)");
    ASSERT_EQ_INT(150, s.kalori, "NOHUT kalorisi 150");

    /* 2. SUC.KURU FASULYE -> Sucuklu Kuru Fasulye (160 kcal), Kuru Fasulye (140) degil */
    s = yerel_hafizada_eslestir(&h, "SUC.KURU FASÜLYE");
    ASSERT_TRUE(s.bulundu, "SUC.KURU FASULYE bulunmali");
    ASSERT_EQ_STR("Sucuklu Kuru Fasulye", s.eslesen_ad, "SUC.KURU FASULYE tam kisaltma eslesmesi");
    ASSERT_EQ_INT(160, s.kalori, "Sucuklu Kuru Fasulye kalorisi 160");

    /* 3. KARNIYARIK/IMAMBAYILDI -> Karniyarik / Imambayildi (155 kcal), Imambayildi (125) degil */
    s = yerel_hafizada_eslestir(&h, "KARNIYARIK/İMAMBAYILDI");
    ASSERT_TRUE(s.bulundu, "KARNIYARIK/IMAMBAYILDI bulunmali");
    ASSERT_EQ_INT(155, s.kalori, "Karniyarik / Imambayildi kalorisi 155");

    /* 4. YOG. ISPANAK -> Yogurtlu Ispanak (95 kcal) */
    s = yerel_hafizada_eslestir(&h, "YOĞ. ISPANAK");
    ASSERT_TRUE(s.bulundu, "YOG. ISPANAK bulunmali");
    ASSERT_EQ_STR("Yoğurtlu Ispanak", s.eslesen_ad, "YOG. ISPANAK -> Yogurtlu Ispanak");
    ASSERT_EQ_INT(95, s.kalori, "Yogurtlu Ispanak kalorisi 95");

    /* 5. FIRIN BAGET -> Firin Tavuk Baget (170 kcal) */
    s = yerel_hafizada_eslestir(&h, "FIRIN BAGET");
    ASSERT_TRUE(s.bulundu, "FIRIN BAGET bulunmali");
    ASSERT_EQ_STR("Fırın Tavuk Baget", s.eslesen_ad, "FIRIN BAGET -> Firin Tavuk Baget");
    ASSERT_EQ_INT(170, s.kalori, "Firin Tavuk Baget kalorisi 170");

    /* 6. KORI SOSL. TAVUK -> Kori Soslu Tavuk (185 kcal) */
    s = yerel_hafizada_eslestir(&h, "KÖRİ SOSL. TAVUK");
    ASSERT_TRUE(s.bulundu, "KORI SOSL. TAVUK bulunmali");
    ASSERT_EQ_INT(185, s.kalori, "Kori Soslu Tavuk kalorisi 185");

    /* 7. Yazim hatasi / ek eksikligi: MERCIMEK CORBA ve IZGARA KOFTESI */
    s = yerel_hafizada_eslestir(&h, "MERCİMEK ÇORBA");
    ASSERT_TRUE(s.bulundu, "MERCIMEK CORBA yazim duzeltmesi");
    ASSERT_EQ_INT(65, s.kalori, "Mercimek Corbasi kalorisi 65");

    s = yerel_hafizada_eslestir(&h, "IZGARA KÖFTESİ");
    ASSERT_TRUE(s.bulundu, "IZGARA KOFTESI yazim duzeltmesi");
    ASSERT_EQ_INT(235, s.kalori, "Izgara Kofte kalorisi 235");

    /* 7b. "/" birincil varyant eslesmesi: SIRON -> Siron / Tavuklu Siron (225 kcal) */
    s = yerel_hafizada_eslestir(&h, "SİRON");
    ASSERT_TRUE(s.bulundu, "SIRON birincil varyant eslesmesi");
    ASSERT_EQ_INT(225, s.kalori, "Siron kalorisi 225");

    /* 8. Yanlis pozitif korumasi: KARISIK SALATA, Karisik Kizartma ile ESLESMEMELI */
    s = yerel_hafizada_eslestir(&h, "KARIŞIK SALATA");
    ASSERT_TRUE(!s.bulundu, "KARISIK SALATA yanlis eslesmemeli");

    /* 9. Mukerrer kayit korumasi */
    int onceki = h.boyut;
    ASSERT_TRUE(!hafizaya_ekle(&h, "Mercimek Çorbası", 65, KAT_CORBA), "Mukerrer ekleme reddedilmeli");
    ASSERT_EQ_INT(onceki, h.boyut, "Mukerrer eklemede boyut degismemeli");
}

static void test_csv_ve_json(void) {
    char hucreler[MAX_SUTUN][MAX_HUCRE_LEN];
    int n = csv_satir_ayristir("\"Et; Tavuk\";MERCİMEK ÇORBASI;\"\"\"Ozel\"\" Menu\"", ';', hucreler, MAX_SUTUN);
    ASSERT_EQ_INT(3, n, "Tirnakli CSV 3 sutun ayristirmali");
    ASSERT_EQ_STR("Et; Tavuk", hucreler[0], "Tirnak ici ayirici korunmali");
    ASSERT_EQ_STR("MERCİMEK ÇORBASI", hucreler[1], "Normal hucre");
    ASSERT_EQ_STR("\"Ozel\" Menu", hucreler[2], "Kacirilmis cift tirnak");

    char escaped[256];
    json_metni_kacir("Test \"Yemek\"\nSatir2", escaped, sizeof(escaped));
    ASSERT_EQ_STR("Test \\\"Yemek\\\"\\nSatir2", escaped, "JSON kacis testi");

    char content[256];
    const char *ok_resp = "{\"choices\":[{\"message\":{\"content\":\"1|KARIŞIK IZGARA|ANA|245\\n2|YOK|YOK|0\"}}]}";
    ASSERT_TRUE(json_content_ayristir(ok_resp, content, sizeof(content)), "JSON content ayristirma");
    ASSERT_TRUE(strstr(content, "1|KARIŞIK IZGARA|ANA|245") != NULL, "JSON icerik dogrulugu");

    const char *err_resp = "{\"error\":{\"message\":\"Bad request\"}}";
    ASSERT_TRUE(!json_content_ayristir(err_resp, content, sizeof(content)), "JSON hata yaniti reddi");
}

static void test_uctan_uca_csv(void) {
    const char *in_path = "/tmp/test_menu_giris.csv";
    const char *out_path = "/tmp/test_menu_cikis.csv";

    FILE *fp = fopen(in_path, "w");
    ASSERT_TRUE(fp != NULL, "Test giris CSV olusturma");
    if (!fp) return;
    fprintf(fp, "01.07.2025 ÇARŞAMBA;02.07.2025 PERŞEMBE\n");
    fprintf(fp, "MERCİMEK ÇORBASI (65 kcal);NOHUT\n");
    fprintf(fp, "SUC.KURU FASÜLYE;YOĞ. ISPANAK\n");
    fprintf(fp, "KARNIYARIK/İMAMBAYILDI;KARIŞIK SALATA\n");
    fclose(fp);

    Hafiza h;
    const char *menu_yolu = varsayilan_menu_yolu();
    ASSERT_TRUE(hafizayi_yukle(&h, menu_yolu), "Uctan uca menu.txt yukleme");

    ProgramAyar ayar;
    memset(&ayar, 0, sizeof(ayar));
    strncpy(ayar.giris_yolu, in_path, sizeof(ayar.giris_yolu) - 1);
    strncpy(ayar.cikis_yolu, out_path, sizeof(ayar.cikis_yolu) - 1);
    strncpy(ayar.hafiza_yolu, menu_yolu, sizeof(ayar.hafiza_yolu) - 1);
    ayar.ai_devre_disi = 1;
    ai_ayarlarini_algila(&ayar);

    IslemIstatistik ist;
    ASSERT_TRUE(csv_isle(&h, &ayar, &ist), "csv_isle basarili olmali");
    ASSERT_EQ_INT(1, ist.zaten_kalorili, "Zaten kalorili hucre 1 kez atlanmali");
    ASSERT_EQ_INT(4, ist.toplam_eslesen, "4 yemek eslesmeli");
    ASSERT_EQ_INT(1, ist.bulunamayan, "KARISIK SALATA bulunamayan olmali");

    FILE *out = fopen(out_path, "r");
    ASSERT_TRUE(out != NULL, "Cikti CSV acilabilmeli");
    if (out) {
        char tum[2048];
        size_t okunan = fread(tum, 1, sizeof(tum) - 1, out);
        tum[okunan] = '\0';
        fclose(out);

        ASSERT_TRUE(strstr(tum, "MERCİMEK ÇORBASI (65 kcal) (") == NULL, "Cift kalori eklenmemeli");
        ASSERT_TRUE(strstr(tum, "Nohut Yemeği (150 kcal)") != NULL, "NOHUT dogru yazilmali");
        ASSERT_TRUE(strstr(tum, "Sucuklu Kuru Fasulye (160 kcal)") != NULL, "SUC.KURU FASULYE dogru yazilmali");
        ASSERT_TRUE(strstr(tum, "Yoğurtlu Ispanak (95 kcal)") != NULL, "YOG. ISPANAK dogru yazilmali");
        ASSERT_TRUE(strstr(tum, "KARNIYARIK/İMAMBAYILDI (155 kcal)") != NULL, "KARNIYARIK/IMAMBAYILDI dogru yazilmali");
    }

    unlink(in_path);
    unlink(out_path);
}

static void test_otomatik_ai_modu(void) {
    ProgramAyar ayar;
    memset(&ayar, 0, sizeof(ayar));
    ayar.ai_devre_disi = 0;
    ai_ayarlarini_algila(&ayar);
    ASSERT_TRUE(ayar.ai_modu != AI_MOD_YOK, "Varsayilan AI modu kapali olmamali");

    YazilmayanKayit liste[2];
    memset(liste, 0, sizeof(liste));
    strncpy(liste[0].orijinal, "KARIŞIK SALATA", sizeof(liste[0].orijinal) - 1);
    strncpy(liste[1].orijinal, "KREMALI MANTAR ÇORBASI", sizeof(liste[1].orijinal) - 1);

    ayar.ai_modu = AI_MOD_OTOMATIK;
    int cozulen = ai_toplu_coz(&ayar, liste, 2);
    ASSERT_EQ_INT(2, cozulen, "Otomatik AI modu 2 eksik yemegi de cozmeli");
    ASSERT_TRUE(liste[0].cozuldu && liste[0].kalori >= 20 && liste[0].kalori <= 100, "KARISIK SALATA makul kalori");
    ASSERT_EQ_INT(KAT_YARDIMCI, liste[0].kategori, "KARISIK SALATA yardimci kategori");
    ASSERT_TRUE(liste[1].cozuldu && liste[1].kalori >= 50 && liste[1].kalori <= 150, "KREMALI MANTAR CORBASI makul kalori");
    ASSERT_EQ_INT(KAT_CORBA, liste[1].kategori, "KREMALI MANTAR CORBASI corba kategori");
}

int main(void) {
    test_normalizasyon();
    test_eslestirme_motoru();
    test_csv_ve_json();
    test_uctan_uca_csv();
    test_otomatik_ai_modu();

    printf("\nTest Sonucu: %d/%d basarili.\n", toplam_test - basarisiz_test, toplam_test);
    return (basarisiz_test == 0) ? 0 : 1;
}
