#include "menu_kalori.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TOKEN 16
#define MAX_TOKEN_LEN 48

const char *kategori_adi(Kategori kat) {
    switch (kat) {
        case KAT_CORBA: return "CORBA";
        case KAT_YARDIMCI: return "YARDIMCI";
        case KAT_ANA:
        default: return "ANA YEMEK";
    }
}

const char *eslesme_turu_adi(EslesmeTuru tur) {
    switch (tur) {
        case ESLESME_TAM: return "Tam";
        case ESLESME_KISALTMA: return "Kisaltma";
        case ESLESME_KELIME: return "Kelime";
        case ESLESME_LEVENSHTEIN: return "Benzerlik";
        case ESLESME_AI: return "AI";
        case ESLESME_YOK:
        default: return "Yok";
    }
}

void hafiza_baslat(Hafiza *h) {
    h->boyut = 0;
    h->degisti = 0;
}

int hafizayi_yukle(Hafiza *h, const char *dosya_adi) {
    hafiza_baslat(h);
    FILE *dosya = fopen(dosya_adi, "r");
    if (dosya == NULL) return 0;

    char satir[256];
    Kategori aktif_kategori = KAT_ANA;

    while (fgets(satir, sizeof(satir), dosya) && h->boyut < MAX_YEMEK) {
        satir[strcspn(satir, "\r\n")] = '\0';

        int rakam_index = -1;
        for (int i = 0; satir[i] != '\0'; i++) {
            if (isdigit((unsigned char)satir[i])) {
                rakam_index = i;
                break;
            }
        }

        if (rakam_index == -1) {
            if (icerir_mi(satir, "corba")) aktif_kategori = KAT_CORBA;
            else if (icerir_mi(satir, "yardimci")) aktif_kategori = KAT_YARDIMCI;
            else if (icerir_mi(satir, "ana yemek")) aktif_kategori = KAT_ANA;
            continue;
        }

        if (rakam_index == 0) continue;

        int kalori = atoi(&satir[rakam_index]);
        if (kalori <= 0) continue;

        char ad_tampon[MAX_AD_LEN];
        int kopya_uzunluk = rakam_index < (MAX_AD_LEN - 1) ? rakam_index : (MAX_AD_LEN - 1);
        strncpy(ad_tampon, satir, (size_t)kopya_uzunluk);
        ad_tampon[kopya_uzunluk] = '\0';

        int len = (int)strlen(ad_tampon);
        while (len > 0 && (isspace((unsigned char)ad_tampon[len - 1]) ||
                           ad_tampon[len - 1] == '-' || ad_tampon[len - 1] == ':' ||
                           ad_tampon[len - 1] == ';' || ad_tampon[len - 1] == ',')) {
            ad_tampon[--len] = '\0';
        }

        char *baslangic = ad_tampon;
        while (*baslangic && (isspace((unsigned char)*baslangic) || *baslangic == '-' || *baslangic == '*')) {
            baslangic++;
        }

        char temiz_ad[MAX_AD_LEN];
        bosluklari_temizle(baslangic, temiz_ad, sizeof(temiz_ad));
        if (temiz_ad[0] == '\0') continue;

        Yemek *y = &h->kayitlar[h->boyut];
        strncpy(y->ad, temiz_ad, sizeof(y->ad) - 1);
        y->ad[sizeof(y->ad) - 1] = '\0';
        metni_normalize_et(y->ad, y->norm_ad, sizeof(y->norm_ad));
        y->kalori = kalori;
        y->kategori = aktif_kategori;
        h->boyut++;
    }

    fclose(dosya);
    h->degisti = 0;
    return 1;
}

int hafizayi_dosyaya_kaydet(const Hafiza *h, const char *dosya_adi) {
    FILE *dosya = fopen(dosya_adi, "w");
    if (dosya == NULL) return 0;

    static const char *basliklar[] = {
        "=== CORBALAR ===",
        "=== YARDIMCI YEMEKLER ===",
        "=== ANA YEMEKLER ==="
    };

    for (int k = 0; k < 3; k++) {
        fprintf(dosya, "%s\n", basliklar[k]);
        for (int i = 0; i < h->boyut; i++) {
            if (h->kayitlar[i].kategori == (Kategori)k) {
                fprintf(dosya, "%s - %d kcal\n", h->kayitlar[i].ad, h->kayitlar[i].kalori);
            }
        }
        fprintf(dosya, "\n");
    }

    fclose(dosya);
    return 1;
}

int hafizaya_ekle(Hafiza *h, const char *yemek_adi, int kalori, Kategori kat) {
    if (h->boyut >= MAX_YEMEK || yemek_adi == NULL || kalori <= 0) return 0;

    char temiz[MAX_AD_LEN];
    char norm[MAX_AD_LEN];
    bosluklari_temizle(yemek_adi, temiz, sizeof(temiz));
    metni_normalize_et(temiz, norm, sizeof(norm));
    if (norm[0] == '\0') return 0;

    /* Mukerrer kayit kontrolu */
    for (int i = 0; i < h->boyut; i++) {
        if (strcmp(h->kayitlar[i].norm_ad, norm) == 0) {
            return 0;
        }
    }

    Yemek *y = &h->kayitlar[h->boyut];
    strncpy(y->ad, temiz, sizeof(y->ad) - 1);
    y->ad[sizeof(y->ad) - 1] = '\0';
    strncpy(y->norm_ad, norm, sizeof(y->norm_ad) - 1);
    y->norm_ad[sizeof(y->norm_ad) - 1] = '\0';
    y->kalori = kalori;
    y->kategori = kat;
    h->boyut++;
    h->degisti = 1;
    return 1;
}

static int kelimelere_ayir(const char *norm, char tokens[][MAX_TOKEN_LEN], int max_tok) {
    int count = 0;
    size_t i = 0;
    while (norm[i] != '\0' && count < max_tok) {
        while (norm[i] == ' ') i++;
        if (norm[i] == '\0') break;
        size_t start = i;
        while (norm[i] != '\0' && norm[i] != ' ') i++;
        size_t len = i - start;
        if (len >= MAX_TOKEN_LEN) len = MAX_TOKEN_LEN - 1;
        memcpy(tokens[count], norm + start, len);
        tokens[count][len] = '\0';
        count++;
    }
    return count;
}

static int corba_iceren_metin(const char *norm) {
    return (strstr(norm, "corba") != NULL);
}

static int genel_tanimlayici_mi(const char *tok) {
    return (strcmp(tok, "yemegi") == 0 || strcmp(tok, "genel") == 0);
}

static EslesmeSonucu sonuc_olustur(const Yemek *y, EslesmeTuru tur, double guven) {
    EslesmeSonucu s;
    s.bulundu = 1;
    s.kalori = y->kalori;
    s.kategori = y->kategori;
    s.tur = tur;
    s.guven = guven;
    strncpy(s.eslesen_ad, y->ad, sizeof(s.eslesen_ad) - 1);
    s.eslesen_ad[sizeof(s.eslesen_ad) - 1] = '\0';
    return s;
}

/* 4 asamali puanli yerel eslestirme motoru:
   1) Kesin normalize tam eslesme
   2) Kisaltma acildiktan sonra tam eslesme
   3) Kelime tabanli (token / Jaccard + kategori korumali) en iyi eslesme
   4) Kontrollu Levenshtein benzerlik eslesmesi */
EslesmeSonucu yerel_hafizada_eslestir(const Hafiza *h, const char *hucre) {
    EslesmeSonucu bos;
    memset(&bos, 0, sizeof(bos));
    bos.kalori = -1;

    char h_norm[MAX_HUCRE_LEN];
    metni_normalize_et(hucre, h_norm, sizeof(h_norm));
    if (strlen(h_norm) < 3) return bos;

    /* 1. ASAMA: Kesin tam eslesme */
    for (int i = 0; i < h->boyut; i++) {
        if (strcmp(h_norm, h->kayitlar[i].norm_ad) == 0) {
            return sonuc_olustur(&h->kayitlar[i], ESLESME_TAM, 1.0);
        }
    }

    /* 1b. ASAMA: "/" ile ayrilmis birincil varyant eslesmesi (orn. "Siron / Tavuklu Siron" -> "SİRON") */
    for (int i = 0; i < h->boyut; i++) {
        const char *slash = strchr(h->kayitlar[i].ad, '/');
        if (slash != NULL) {
            char birincil[MAX_AD_LEN];
            size_t plen = (size_t)(slash - h->kayitlar[i].ad);
            if (plen >= sizeof(birincil)) plen = sizeof(birincil) - 1;
            memcpy(birincil, h->kayitlar[i].ad, plen);
            birincil[plen] = '\0';

            char p_norm[MAX_AD_LEN];
            metni_normalize_et(birincil, p_norm, sizeof(p_norm));
            if (p_norm[0] != '\0' && strcmp(h_norm, p_norm) == 0) {
                return sonuc_olustur(&h->kayitlar[i], ESLESME_TAM, 0.98);
            }
        }
    }

    /* 2. ASAMA: Kisaltma acarak tam eslesme */
    char h_acik[MAX_HUCRE_LEN];
    kisaltmalari_ac(h_norm, h_acik, sizeof(h_acik));
    if (strcmp(h_acik, h_norm) != 0) {
        for (int i = 0; i < h->boyut; i++) {
            if (strcmp(h_acik, h->kayitlar[i].norm_ad) == 0) {
                return sonuc_olustur(&h->kayitlar[i], ESLESME_KISALTMA, 0.96);
            }
        }
    }

    int giris_corba = corba_iceren_metin(h_acik);
    char h_tok[MAX_TOKEN][MAX_TOKEN_LEN];
    int h_tok_n = kelimelere_ayir(h_acik, h_tok, MAX_TOKEN);

    /* 3. ASAMA: Kelime tabanli en iyi eslesme (kategori korumali) */
    int en_iyi_idx = -1;
    double en_iyi_skor = 0.0;
    int en_kucuk_fark = 999;

    for (int i = 0; i < h->boyut; i++) {
        const char *m_norm = h->kayitlar[i].norm_ad;
        int aday_corba = (h->kayitlar[i].kategori == KAT_CORBA) || corba_iceren_metin(m_norm);

        /* Ana yemek / yardimci yemek yanlislikla corbaya donusmesin (NOHUT -> Nohutlu Yogurt Corbasi hatasi) */
        if (giris_corba != aday_corba) continue;

        char m_tok[MAX_TOKEN][MAX_TOKEN_LEN];
        int m_tok_n = kelimelere_ayir(m_norm, m_tok, MAX_TOKEN);
        if (m_tok_n == 0) continue;

        int ortak = 0;
        for (int a = 0; a < h_tok_n; a++) {
            for (int b = 0; b < m_tok_n; b++) {
                if (strcmp(h_tok[a], m_tok[b]) == 0) {
                    ortak++;
                    break;
                }
            }
        }
        if (ortak == 0) continue;

        /* Tek kelimelik giris (orn. NOHUT -> Nohut Yemegi, BOREK -> Borek (Genel)) */
        if (h_tok_n == 1) {
            if (ortak == 1 && m_tok_n == 2) {
                int diger_genel = (strcmp(m_tok[0], h_tok[0]) == 0 && genel_tanimlayici_mi(m_tok[1])) ||
                                  (strcmp(m_tok[1], h_tok[0]) == 0 && genel_tanimlayici_mi(m_tok[0]));
                if (diger_genel) {
                    double skor = 0.90;
                    if (skor > en_iyi_skor) {
                        en_iyi_skor = skor;
                        en_iyi_idx = i;
                        en_kucuk_fark = harf_farki_hesapla(h_acik, m_norm);
                    }
                }
            }
            continue;
        }

        /* Cok kelimelik giris: en az 2 ortak kelime ve Jaccard >= 0.60 */
        int birlesim = h_tok_n + m_tok_n - ortak;
        double jaccard = (double)ortak / (double)birlesim;
        if (ortak >= 2 && jaccard >= 0.60) {
            int fark = harf_farki_hesapla(h_acik, m_norm);
            if (jaccard > en_iyi_skor + 1e-6 ||
                (jaccard >= en_iyi_skor - 1e-6 && fark < en_kucuk_fark)) {
                en_iyi_skor = jaccard;
                en_iyi_idx = i;
                en_kucuk_fark = fark;
            }
        }
    }

    if (en_iyi_idx != -1) {
        return sonuc_olustur(&h->kayitlar[en_iyi_idx], ESLESME_KELIME, en_iyi_skor);
    }

    /* 4. ASAMA: Kontrollu Levenshtein yazim hatasi kontrolu */
    size_t h_len = strlen(h_acik);
    if (h_len >= 5) {
        int en_iyi_lev = -1;
        int en_az_fark = 999;

        for (int i = 0; i < h->boyut; i++) {
            const char *m_norm = h->kayitlar[i].norm_ad;
            int aday_corba = (h->kayitlar[i].kategori == KAT_CORBA) || corba_iceren_metin(m_norm);
            if (giris_corba != aday_corba) continue;

            size_t m_len = strlen(m_norm);
            size_t max_len = h_len > m_len ? h_len : m_len;
            int izinli = (max_len >= 8) ? 2 : 1;

            if ((int)(h_len > m_len ? h_len - m_len : m_len - h_len) > izinli) continue;

            int fark = harf_farki_hesapla(h_acik, m_norm);
            double oran = (double)fark / (double)max_len;
            if (fark <= izinli && oran <= 0.22 && fark < en_az_fark) {
                en_az_fark = fark;
                en_iyi_lev = i;
            }
        }

        if (en_iyi_lev != -1) {
            size_t m_len = strlen(h->kayitlar[en_iyi_lev].norm_ad);
            size_t max_len = h_len > m_len ? h_len : m_len;
            double guven = 1.0 - ((double)en_az_fark / (double)max_len);
            return sonuc_olustur(&h->kayitlar[en_iyi_lev], ESLESME_LEVENSHTEIN, guven);
        }
    }

    return bos;
}
