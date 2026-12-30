#define _POSIX_C_SOURCE 200809L

#include "menu_kalori.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    char baslik[MAX_HUCRE_LEN];
    int toplam_kalori;
    int yemek_sayisi;
} GunOzeti;

char csv_ayirici_tespit_et(const char *dosya_yolu) {
    FILE *fp = fopen(dosya_yolu, "r");
    if (fp == NULL) return ';';

    char satir[MAX_SATIR_LEN];
    int noktali = 0, virgul = 0;
    int satir_sayisi = 0;

    while (satir_sayisi < 10 && fgets(satir, sizeof(satir), fp)) {
        int tirnak = 0;
        for (size_t i = 0; satir[i] != '\0'; i++) {
            if (satir[i] == '"') {
                tirnak = !tirnak;
            } else if (!tirnak) {
                if (satir[i] == ';') noktali++;
                else if (satir[i] == ',') virgul++;
            }
        }
        satir_sayisi++;
    }

    fclose(fp);
    return (virgul > noktali) ? ',' : ';';
}

/* RFC-4180 uyumlu CSV satir ayristirici (tirnak ici ayiricilari ve "" kacislarini destekler) */
int csv_satir_ayristir(const char *satir, char ayirici, char hucreler[][MAX_HUCRE_LEN], int max_hucre) {
    int col = 0;
    size_t i = 0;
    size_t len = strlen(satir);

    if (len == 0) {
        if (max_hucre > 0) hucreler[0][0] = '\0';
        return 1;
    }

    while (col < max_hucre) {
        size_t j = 0;
        int tirnakta = 0;

        if (satir[i] == '"') {
            tirnakta = 1;
            i++;
        }

        while (satir[i] != '\0') {
            if (tirnakta) {
                if (satir[i] == '"') {
                    if (satir[i + 1] == '"') {
                        if (j + 1 < MAX_HUCRE_LEN) hucreler[col][j++] = '"';
                        i += 2;
                    } else {
                        tirnakta = 0;
                        i++;
                    }
                } else {
                    if (j + 1 < MAX_HUCRE_LEN) hucreler[col][j++] = satir[i];
                    i++;
                }
            } else {
                if (satir[i] == ayirici) {
                    break;
                }
                if (j + 1 < MAX_HUCRE_LEN) hucreler[col][j++] = satir[i];
                i++;
            }
        }

        hucreler[col][j] = '\0';
        col++;

        if (satir[i] == ayirici) {
            i++;
            /* Satir sonunda ayirici varsa bos son hucreyi de ekle */
            if (satir[i] == '\0' && col < max_hucre) {
                hucreler[col][0] = '\0';
                col++;
                break;
            }
        } else {
            break;
        }
    }

    return col;
}

void csv_hucre_yaz(void *fp_void, const char *hucre, char ayirici) {
    FILE *fp = (FILE *)fp_void;
    int tirnak_gerekli = 0;

    for (size_t i = 0; hucre[i] != '\0'; i++) {
        if (hucre[i] == ayirici || hucre[i] == '"' || hucre[i] == '\n' || hucre[i] == '\r') {
            tirnak_gerekli = 1;
            break;
        }
    }

    if (!tirnak_gerekli) {
        fputs(hucre, fp);
        return;
    }

    fputc('"', fp);
    for (size_t i = 0; hucre[i] != '\0'; i++) {
        if (hucre[i] == '"') fputs("\"\"", fp);
        else fputc(hucre[i], fp);
    }
    fputc('"', fp);
}

static int mevcut_kalori_cek(const char *metin) {
    const char *p = strstr(metin, "kcal");
    if (p == NULL) p = strstr(metin, "KCAL");
    if (p == NULL) return 0;
    while (p > metin && !isdigit((unsigned char)*(p - 1))) p--;
    while (p > metin && isdigit((unsigned char)*(p - 1))) p--;
    return atoi(p);
}

static int gun_satiri_mi(const char hucreler[][MAX_HUCRE_LEN], int sutun_sayisi) {
    int tarih_sayisi = 0;
    for (int c = 0; c < sutun_sayisi; c++) {
        int rakam = 0, nokta = 0;
        for (size_t i = 0; hucreler[c][i] != '\0'; i++) {
            if (isdigit((unsigned char)hucreler[c][i])) rakam++;
            else if (hucreler[c][i] == '.' || hucreler[c][i] == '/') nokta++;
        }
        if (rakam >= 4 && nokta >= 2) {
            tarih_sayisi++;
        }
    }
    return (tarih_sayisi >= 2);
}

int csv_isle(Hafiza *h, const ProgramAyar *ayar, IslemIstatistik *ist) {
    memset(ist, 0, sizeof(*ist));

    FILE *giris = fopen(ayar->giris_yolu, "r");
    if (giris == NULL) {
        printf("\nHata: Giris dosyasi acilamadi -> %s\n", ayar->giris_yolu);
        return 0;
    }

    char ayirici = csv_ayirici_tespit_et(ayar->giris_yolu);

    char gecici_yolu[] = "/tmp/menu_kalori_tmp_XXXXXX";
    int tmp_fd = mkstemp(gecici_yolu);
    if (tmp_fd < 0) {
        printf("\nHata: Gecici dosya olusturulamadi!\n");
        fclose(giris);
        return 0;
    }
    (void)fchmod(tmp_fd, 0600);
    FILE *gecici = fdopen(tmp_fd, "w");
    if (gecici == NULL) {
        close(tmp_fd);
        unlink(gecici_yolu);
        fclose(giris);
        return 0;
    }

    YazilmayanKayit yazilmayanlar[MAX_YAZILMAYAN];
    int yazilmayan_sayisi = 0;

    GunOzeti gunler[64];
    int toplam_gun = 0;
    int aktif_gun_index[MAX_SUTUN];
    for (int i = 0; i < MAX_SUTUN; i++) aktif_gun_index[i] = -1;

    char satir[MAX_SATIR_LEN];
    char hucreler[MAX_SUTUN][MAX_HUCRE_LEN];
    int ilk_satir = 1;

    /* --- 1. ASAMA: Yerel Hafiza ile Ana Tarama --- */
    while (fgets(satir, sizeof(satir), giris)) {
        satir[strcspn(satir, "\r\n")] = '\0';
        char *ptr = satir;

        if (ilk_satir) {
            if ((unsigned char)ptr[0] == 0xEF &&
                (unsigned char)ptr[1] == 0xBB &&
                (unsigned char)ptr[2] == 0xBF) {
                ptr += 3;
            }
            ilk_satir = 0;
        }

        int sutun_sayisi = csv_satir_ayristir(ptr, ayirici, hucreler, MAX_SUTUN);

        /* Gunluk rapor icin tarih satirini izle */
        if (gun_satiri_mi(hucreler, sutun_sayisi)) {
            for (int c = 0; c < MAX_SUTUN; c++) aktif_gun_index[c] = -1;
            for (int c = 0; c < sutun_sayisi && toplam_gun < 64; c++) {
                char temiz[MAX_HUCRE_LEN];
                bosluklari_temizle(hucreler[c], temiz, sizeof(temiz));
                if (temiz[0] != '\0') {
                    strncpy(gunler[toplam_gun].baslik, temiz, sizeof(gunler[toplam_gun].baslik) - 1);
                    gunler[toplam_gun].baslik[sizeof(gunler[toplam_gun].baslik) - 1] = '\0';
                    gunler[toplam_gun].toplam_kalori = 0;
                    gunler[toplam_gun].yemek_sayisi = 0;
                    aktif_gun_index[c] = toplam_gun;
                    toplam_gun++;
                }
            }
        }

        for (int c = 0; c < sutun_sayisi; c++) {
            char temiz[MAX_HUCRE_LEN];
            bosluklari_temizle(hucreler[c], temiz, sizeof(temiz));

            char cikti_hucre[MAX_HUCRE_LEN + 32];

            if (temiz[0] == '\0') {
                cikti_hucre[0] = '\0';
            } else if (zaten_kalori_var_mi(temiz)) {
                strncpy(cikti_hucre, temiz, sizeof(cikti_hucre) - 1);
                cikti_hucre[sizeof(cikti_hucre) - 1] = '\0';
                ist->zaten_kalorili++;
                int mevcut_kal = mevcut_kalori_cek(temiz);
                if (mevcut_kal > 0 && c < MAX_SUTUN && aktif_gun_index[c] >= 0) {
                    gunler[aktif_gun_index[c]].toplam_kalori += mevcut_kal;
                    gunler[aktif_gun_index[c]].yemek_sayisi++;
                }
            } else if (tarih_veya_baslik_mi(temiz)) {
                strncpy(cikti_hucre, temiz, sizeof(cikti_hucre) - 1);
                cikti_hucre[sizeof(cikti_hucre) - 1] = '\0';
            } else {
                EslesmeSonucu sonuc = yerel_hafizada_eslestir(h, temiz);

                if (sonuc.bulundu) {
                    const char *yazilacak_ad = (sonuc.tur == ESLESME_TAM) ? temiz : sonuc.eslesen_ad;
                    snprintf(cikti_hucre, sizeof(cikti_hucre), "%s (%d kcal)", yazilacak_ad, sonuc.kalori);

                    if (sonuc.tur == ESLESME_TAM) ist->tam_eslesme++;
                    else if (sonuc.tur == ESLESME_KISALTMA) ist->kisaltma_eslesme++;
                    else if (sonuc.tur == ESLESME_KELIME) ist->kelime_eslesme++;
                    else if (sonuc.tur == ESLESME_LEVENSHTEIN) ist->levenshtein_eslesme++;
                    ist->toplam_eslesen++;

                    if (sonuc.guven < 0.85) {
                        ist->dusuk_guven_sayisi++;
                        printf("  [Inceleme Onerisi] '%s' -> '%s' (%d kcal) [%s, guven: %.0f%%]\n",
                               temiz, sonuc.eslesen_ad, sonuc.kalori,
                               eslesme_turu_adi(sonuc.tur), sonuc.guven * 100.0);
                    } else if (ayar->debug && sonuc.tur != ESLESME_TAM) {
                        printf("  [%s] '%s' -> '%s' (%d kcal)\n",
                               eslesme_turu_adi(sonuc.tur), temiz, sonuc.eslesen_ad, sonuc.kalori);
                    }

                    if (c < MAX_SUTUN && aktif_gun_index[c] >= 0) {
                        gunler[aktif_gun_index[c]].toplam_kalori += sonuc.kalori;
                        gunler[aktif_gun_index[c]].yemek_sayisi++;
                    }
                } else {
                    strncpy(cikti_hucre, temiz, sizeof(cikti_hucre) - 1);
                    cikti_hucre[sizeof(cikti_hucre) - 1] = '\0';

                    if (yazilmayan_sayisi < MAX_YAZILMAYAN) {
                        int zaten_var = 0;
                        for (int i = 0; i < yazilmayan_sayisi; i++) {
                            if (strcmp(yazilmayanlar[i].orijinal, temiz) == 0) {
                                zaten_var = 1;
                                break;
                            }
                        }
                        if (!zaten_var) {
                            strncpy(yazilmayanlar[yazilmayan_sayisi].orijinal, temiz, MAX_HUCRE_LEN - 1);
                            yazilmayanlar[yazilmayan_sayisi].orijinal[MAX_HUCRE_LEN - 1] = '\0';
                            yazilmayanlar[yazilmayan_sayisi].duzeltilmis[0] = '\0';
                            yazilmayanlar[yazilmayan_sayisi].kalori = -1;
                            yazilmayanlar[yazilmayan_sayisi].kategori = KAT_ANA;
                            yazilmayanlar[yazilmayan_sayisi].cozuldu = 0;
                            yazilmayan_sayisi++;
                        }
                    }
                }
            }

            csv_hucre_yaz(gecici, cikti_hucre, ayirici);
            if (c + 1 < sutun_sayisi) fputc(ayirici, gecici);
        }
        fputc('\n', gecici);
    }

    fclose(giris);
    fclose(gecici);

    /* --- 2. ASAMA: Opsiyonel Ucretsiz AI Toplu Cozumleme --- */
    if (yazilmayan_sayisi > 0 && ayar->ai_modu != AI_MOD_YOK) {
        printf("\n=== Bulunamayan %d yemek ucretsiz AI ile arastiriliyor (%s / %s) ===\n",
               yazilmayan_sayisi, ai_modu_adi(ayar->ai_modu), ayar->ai_model);
        int cozulen = ai_toplu_coz(ayar, yazilmayanlar, yazilmayan_sayisi);
        for (int i = 0; i < yazilmayan_sayisi; i++) {
            if (yazilmayanlar[i].cozuldu) {
                printf("  [AI Ogrendi] '%s' -> '%s' [%s - %d kcal]\n",
                       yazilmayanlar[i].orijinal,
                       yazilmayanlar[i].duzeltilmis,
                       kategori_adi(yazilmayanlar[i].kategori),
                       yazilmayanlar[i].kalori);
                hafizaya_ekle(h, yazilmayanlar[i].duzeltilmis,
                              yazilmayanlar[i].kalori, yazilmayanlar[i].kategori);
            }
        }
        if (cozulen == 0) {
            printf("  AI yeni yemek cozemedi.\n");
        }
    }

    /* --- 3. ASAMA: Final CSV Yazimi (dry-run degilse) --- */
    FILE *gecici_oku = fopen(gecici_yolu, "r");
    FILE *cikis = NULL;
    if (!ayar->kuru_calistir) {
        cikis = fopen(ayar->cikis_yolu, "w");
        if (cikis == NULL) {
            printf("\nHata: Cikis dosyasi yazilamadi -> %s\n", ayar->cikis_yolu);
            if (gecici_oku) fclose(gecici_oku);
            unlink(gecici_yolu);
            return 0;
        }
        /* Excel Turkce UTF-8 uyumlulugu icin BOM */
        fprintf(cikis, "\xEF\xBB\xBF");
    }

    if (gecici_oku != NULL) {
        while (fgets(satir, sizeof(satir), gecici_oku)) {
            satir[strcspn(satir, "\r\n")] = '\0';
            int sutun_sayisi = csv_satir_ayristir(satir, ayirici, hucreler, MAX_SUTUN);

            for (int c = 0; c < sutun_sayisi; c++) {
                char cikti_hucre[MAX_HUCRE_LEN + 32];
                int eslesti = 0;

                for (int i = 0; i < yazilmayan_sayisi; i++) {
                    if (yazilmayanlar[i].cozuldu && strcmp(hucreler[c], yazilmayanlar[i].orijinal) == 0) {
                        snprintf(cikti_hucre, sizeof(cikti_hucre), "%s (%d kcal)",
                                 yazilmayanlar[i].duzeltilmis, yazilmayanlar[i].kalori);
                        ist->ai_eslesme++;
                        ist->toplam_eslesen++;
                        eslesti = 1;
                        break;
                    }
                }

                if (!eslesti) {
                    strncpy(cikti_hucre, hucreler[c], sizeof(cikti_hucre) - 1);
                    cikti_hucre[sizeof(cikti_hucre) - 1] = '\0';
                }

                if (cikis != NULL) {
                    csv_hucre_yaz(cikis, cikti_hucre, ayirici);
                    if (c + 1 < sutun_sayisi) fputc(ayirici, cikis);
                }
            }
            if (cikis != NULL) fputc('\n', cikis);
        }
        fclose(gecici_oku);
    }

    if (cikis != NULL) fclose(cikis);
    unlink(gecici_yolu);

    /* Hafiza degistiyse tek seferde kaydet */
    if (h->degisti && !ayar->kuru_calistir) {
        if (hafizayi_dosyaya_kaydet(h, ayar->hafiza_yolu)) {
            h->degisti = 0;
        }
    }

    int kalan = 0;
    for (int i = 0; i < yazilmayan_sayisi; i++) {
        if (!yazilmayanlar[i].cozuldu) kalan++;
    }
    ist->bulunamayan = kalan;

    if (kalan > 0) {
        printf("\n=== Kalorisi Bulunamayan Yemekler (%d adet) ===\n", kalan);
        for (int i = 0; i < yazilmayan_sayisi; i++) {
            if (!yazilmayanlar[i].cozuldu) {
                printf("  - %s\n", yazilmayanlar[i].orijinal);
            }
        }
    }

    if (ayar->rapor_goster && toplam_gun > 0) {
        printf("\n=== Gunluk Kalori Ozeti (100g porsiyon toplami) ===\n");
        for (int g = 0; g < toplam_gun; g++) {
            if (gunler[g].yemek_sayisi > 0) {
                printf("  %-26s : %2d yemek | toplam %4d kcal | ort. %3d kcal\n",
                       gunler[g].baslik,
                       gunler[g].yemek_sayisi,
                       gunler[g].toplam_kalori,
                       gunler[g].toplam_kalori / gunler[g].yemek_sayisi);
            }
        }
    }

    return 1;
}
