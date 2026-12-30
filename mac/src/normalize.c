#include "menu_kalori.h"

#include <ctype.h>
#include <string.h>

void bosluklari_temizle(const char *giris, char *cikis, size_t max_len) {
    if (max_len == 0) return;
    if (giris == NULL) {
        cikis[0] = '\0';
        return;
    }

    size_t i = 0;
    while (giris[i] != '\0' && isspace((unsigned char)giris[i])) {
        i++;
    }

    size_t j = 0;
    int onceki_bosluk = 0;
    for (; giris[i] != '\0' && j + 1 < max_len; i++) {
        unsigned char c = (unsigned char)giris[i];
        if (isspace(c)) {
            if (!onceki_bosluk && j > 0) {
                cikis[j++] = ' ';
                onceki_bosluk = 1;
            }
        } else {
            cikis[j++] = (char)c;
            onceki_bosluk = 0;
        }
    }

    while (j > 0 && cikis[j - 1] == ' ') {
        j--;
    }
    cikis[j] = '\0';
}

/* UTF-8 Turkce karakterleri (NFC ve macOS NFD kombinasyonlari dahil) ASCII kucuk harfe cevirir,
   noktalama isaretlerini tek bosluga normalize eder. */
void metni_normalize_et(const char *giris, char *cikis, size_t max_len) {
    if (max_len == 0) return;
    if (giris == NULL) {
        cikis[0] = '\0';
        return;
    }

    size_t i = 0, j = 0;
    int onceki_bosluk = 1; /* bastaki bosluklari atlamak icin */

    while (giris[i] != '\0' && j + 1 < max_len) {
        unsigned char c = (unsigned char)giris[i];
        char out = 0;

        /* macOS / Excel NFD birlestirici isaretler (U+0300 - U+036F: 0xCC 0x80..0xBF, 0xCD 0x80..0xAF) */
        if ((c == 0xCC || c == 0xCD) && giris[i + 1] != '\0') {
            i += 2;
            continue;
        }

        if (c == 0xC3 && giris[i + 1] != '\0') {
            unsigned char n = (unsigned char)giris[i + 1];
            if (n == 0x87 || n == 0xA7) { out = 'c'; i += 2; }      /* Ç, ç */
            else if (n == 0x96 || n == 0xB6) { out = 'o'; i += 2; } /* Ö, ö */
            else if (n == 0x9C || n == 0xBC) { out = 'u'; i += 2; } /* Ü, ü */
            else if (n == 0x82 || n == 0xA2) { out = 'a'; i += 2; } /* Â, â */
            else if (n == 0x8E || n == 0xAE) { out = 'i'; i += 2; } /* Î, î */
            else if (n == 0x9B || n == 0xBB) { out = 'u'; i += 2; } /* Û, û */
            else { i += 2; continue; }
        } else if (c == 0xC4 && giris[i + 1] != '\0') {
            unsigned char n = (unsigned char)giris[i + 1];
            if (n == 0x9E || n == 0x9F) { out = 'g'; i += 2; }      /* Ğ, ğ */
            else if (n == 0xB0 || n == 0xB1) { out = 'i'; i += 2; } /* İ, ı */
            else { i += 2; continue; }
        } else if (c == 0xC5 && giris[i + 1] != '\0') {
            unsigned char n = (unsigned char)giris[i + 1];
            if (n == 0x9E || n == 0x9F) { out = 's'; i += 2; }      /* Ş, ş */
            else { i += 2; continue; }
        } else if (c == 0xE2 && giris[i + 1] != '\0' && giris[i + 2] != '\0') {
            /* Tipografik tirnak / tire (’, “, ”, –) -> bosluk */
            out = ' ';
            i += 3;
        } else if (c >= 0x80) {
            /* Diger cok baytli UTF-8 karakterleri atla */
            i++;
            continue;
        } else if (isalnum(c)) {
            out = (char)tolower(c);
            i++;
        } else {
            /* Bosluk ve noktalama (/, ., -, (, ), vb.) -> tek bosluk */
            out = ' ';
            i++;
        }

        if (out == ' ') {
            if (!onceki_bosluk) {
                cikis[j++] = ' ';
                onceki_bosluk = 1;
            }
        } else if (out != 0) {
            cikis[j++] = out;
            onceki_bosluk = 0;
        }
    }

    while (j > 0 && cikis[j - 1] == ' ') {
        j--;
    }
    cikis[j] = '\0';
}

typedef struct {
    const char *kisa;
    const char *uzun;
} KisaltmaCifti;

static const KisaltmaCifti KISALTMALAR[] = {
    {"sosl", "soslu"},
    {"yog", "yogurtlu"},
    {"suc", "sucuklu"},
    {"kiy", "kiymali"},
    {"zeyt", "zeytinyagli"},
    {"zey", "zeytinyagli"},
    {"tav", "tavuk"},
    {"fir", "firin"},
    {"izg", "izgara"},
    {"pat", "patates"},
    {"seb", "sebzeli"},
    {"mant", "mantarli"},
    {"kas", "kasarli"},
    {"terb", "terbiyeli"},
    {"krem", "kremali"},
    {"dom", "domates"},
    {"merc", "mercimek"},
    {"fas", "fasulye"},
    {"pil", "pilavi"},
    {"cor", "corbasi"},
    {"mak", "makarna"}
};

void kisaltmalari_ac(const char *norm_giris, char *cikis, size_t max_len) {
    if (max_len == 0) return;
    if (norm_giris == NULL) {
        cikis[0] = '\0';
        return;
    }

    size_t kisaltma_sayisi = sizeof(KISALTMALAR) / sizeof(KISALTMALAR[0]);
    size_t i = 0, j = 0;

    while (norm_giris[i] != '\0' && j + 1 < max_len) {
        while (norm_giris[i] == ' ') i++;
        if (norm_giris[i] == '\0') break;

        size_t start = i;
        while (norm_giris[i] != '\0' && norm_giris[i] != ' ') i++;
        size_t tok_len = i - start;

        char token[64];
        if (tok_len >= sizeof(token)) tok_len = sizeof(token) - 1;
        memcpy(token, norm_giris + start, tok_len);
        token[tok_len] = '\0';

        const char *eklenecek = token;
        for (size_t k = 0; k < kisaltma_sayisi; k++) {
            if (strcmp(token, KISALTMALAR[k].kisa) == 0) {
                eklenecek = KISALTMALAR[k].uzun;
                break;
            }
        }

        if (j > 0 && j + 1 < max_len) {
            cikis[j++] = ' ';
        }
        size_t e_len = strlen(eklenecek);
        for (size_t m = 0; m < e_len && j + 1 < max_len; m++) {
            cikis[j++] = eklenecek[m];
        }
    }
    cikis[j] = '\0';
}

int icerir_mi(const char *metin, const char *aranan) {
    char m_norm[MAX_HUCRE_LEN], a_norm[MAX_HUCRE_LEN];
    metni_normalize_et(metin, m_norm, sizeof(m_norm));
    metni_normalize_et(aranan, a_norm, sizeof(a_norm));
    if (a_norm[0] == '\0') return 0;
    return strstr(m_norm, a_norm) != NULL;
}

int zaten_kalori_var_mi(const char *metin) {
    if (metin == NULL) return 0;
    char norm[MAX_HUCRE_LEN];
    metni_normalize_et(metin, norm, sizeof(norm));
    if (strstr(norm, "kcal") != NULL) {
        /* Yaninda en az bir rakam varsa zaten kalorisi yazilmistir */
        for (size_t i = 0; norm[i] != '\0'; i++) {
            if (isdigit((unsigned char)norm[i])) return 1;
        }
    }
    return 0;
}

int tarih_veya_baslik_mi(const char *metin) {
    if (metin == NULL) return 1;

    int harf = 0, rakam = 0, tarih_ayirici = 0;
    for (int i = 0; metin[i] != '\0'; i++) {
        unsigned char c = (unsigned char)metin[i];
        if (isalpha(c) || c >= 128) harf++;
        else if (isdigit(c)) rakam++;
        else if (c == '.' || c == '/' || c == '-') tarih_ayirici++;
    }

    if (harf < 3) return 1;
    if (rakam >= 2 && (tarih_ayirici >= 1 || rakam >= harf)) return 1;

    char norm[MAX_HUCRE_LEN];
    metni_normalize_et(metin, norm, sizeof(norm));
    if (strlen(norm) < 3) return 1;

    static const char *atlananlar[] = {
        "pazartesi", "sali", "carsamba", "persembe", "cuma", "cumartesi", "pazar",
        "ocak", "subat", "mart", "nisan", "mayis", "haziran",
        "temmuz", "agustos", "eylul", "ekim", "kasim", "aralik",
        "tarih", "gunler", "yemek listesi", "yemek menusu", "aylik menu",
        "ogle yemegi", "aksam yemegi", "kahvalti", "kalori", "toplam"
    };
    size_t adet = sizeof(atlananlar) / sizeof(atlananlar[0]);

    for (size_t i = 0; i < adet; i++) {
        if (strstr(norm, atlananlar[i]) != NULL) {
            return 1;
        }
    }
    return 0;
}

int harf_farki_hesapla(const char *s1, const char *s2) {
    int len1 = (int)strlen(s1);
    int len2 = (int)strlen(s2);
    if (len1 > 120) len1 = 120;
    if (len2 > 120) len2 = 120;

    int dp[121][121];
    for (int i = 0; i <= len1; i++) dp[i][0] = i;
    for (int j = 0; j <= len2; j++) dp[0][j] = j;

    for (int i = 1; i <= len1; i++) {
        for (int j = 1; j <= len2; j++) {
            int maliyet = (s1[i - 1] == s2[j - 1]) ? 0 : 1;
            int sil = dp[i - 1][j] + 1;
            int ekle = dp[i][j - 1] + 1;
            int degistir = dp[i - 1][j - 1] + maliyet;

            int min_val = sil < ekle ? sil : ekle;
            if (degistir < min_val) min_val = degistir;
            dp[i][j] = min_val;
        }
    }
    return dp[len1][len2];
}

void macos_dosya_yolunu_temizle(char *yol) {
    if (yol == NULL) return;
    yol[strcspn(yol, "\r\n")] = '\0';

    size_t len = strlen(yol);
    while (len > 0 && isspace((unsigned char)yol[len - 1])) {
        yol[--len] = '\0';
    }

    size_t start = 0;
    while (yol[start] != '\0' && isspace((unsigned char)yol[start])) {
        start++;
    }
    if (start > 0) {
        memmove(yol, yol + start, len - start + 1);
        len -= start;
    }

    if (len >= 2 && (yol[0] == '"' || yol[0] == '\'') &&
        (yol[len - 1] == '"' || yol[len - 1] == '\'')) {
        memmove(yol, yol + 1, len - 2);
        yol[len - 2] = '\0';
    }

    char temiz[512];
    size_t j = 0;
    for (size_t i = 0; yol[i] != '\0' && j + 1 < sizeof(temiz); i++) {
        if (yol[i] == '\\' && yol[i + 1] != '\0') {
            i++;
        }
        temiz[j++] = yol[i];
    }
    temiz[j] = '\0';
    strcpy(yol, temiz);
}
