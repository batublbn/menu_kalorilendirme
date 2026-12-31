#ifndef MENU_KALORI_H
#define MENU_KALORI_H

#include <stddef.h>

#define MAX_YEMEK 2000
#define MAX_YAZILMAYAN 512
#define MAX_AD_LEN 128
#define MAX_HUCRE_LEN 256
#define MAX_SATIR_LEN 4096
#define MAX_SUTUN 64

typedef enum {
    KAT_CORBA = 0,
    KAT_YARDIMCI = 1,
    KAT_ANA = 2
} Kategori;

typedef enum {
    ESLESME_YOK = 0,
    ESLESME_TAM = 1,
    ESLESME_KISALTMA = 2,
    ESLESME_KELIME = 3,
    ESLESME_LEVENSHTEIN = 4,
    ESLESME_AI = 5
} EslesmeTuru;

typedef enum {
    AI_MOD_YOK = 0,
    AI_MOD_OLLAMA = 1,
    AI_MOD_GITHUB_FREE = 2,
    AI_MOD_GEMINI_FREE = 3,
    AI_MOD_OTOMATIK = 4
} AiModu;

typedef struct {
    char ad[MAX_AD_LEN];
    char norm_ad[MAX_AD_LEN];
    int kalori;
    Kategori kategori;
} Yemek;

typedef struct {
    Yemek kayitlar[MAX_YEMEK];
    int boyut;
    int degisti;
} Hafiza;

typedef struct {
    int bulundu;
    int kalori;
    Kategori kategori;
    EslesmeTuru tur;
    double guven; /* 0.0 - 1.0 */
    char eslesen_ad[MAX_AD_LEN];
} EslesmeSonucu;

typedef struct {
    char orijinal[MAX_HUCRE_LEN];
    char duzeltilmis[MAX_HUCRE_LEN];
    int kalori;
    Kategori kategori;
    int cozuldu;
} YazilmayanKayit;

typedef struct {
    char giris_yolu[512];
    char cikis_yolu[512];
    char hafiza_yolu[512];
    AiModu ai_modu;
    char ai_model[128];
    char ollama_host[256];
    int ai_devre_disi;
    int rapor_goster;
    int kuru_calistir; /* --dry-run */
    int debug;
} ProgramAyar;

typedef struct {
    int tam_eslesme;
    int kisaltma_eslesme;
    int kelime_eslesme;
    int levenshtein_eslesme;
    int ai_eslesme;
    int zaten_kalorili;
    int dusuk_guven_sayisi;
    int toplam_eslesen;
    int bulunamayan;
} IslemIstatistik;

/* normalize.c */
void bosluklari_temizle(const char *giris, char *cikis, size_t max_len);
void metni_normalize_et(const char *giris, char *cikis, size_t max_len);
void kisaltmalari_ac(const char *norm_giris, char *cikis, size_t max_len);
int icerir_mi(const char *metin, const char *aranan);
int zaten_kalori_var_mi(const char *metin);
int tarih_veya_baslik_mi(const char *metin);
int harf_farki_hesapla(const char *s1, const char *s2);
void macos_dosya_yolunu_temizle(char *yol);

/* matcher.c */
void hafiza_baslat(Hafiza *h);
int hafizayi_yukle(Hafiza *h, const char *dosya_adi);
int hafizayi_dosyaya_kaydet(const Hafiza *h, const char *dosya_adi);
int hafizaya_ekle(Hafiza *h, const char *yemek_adi, int kalori, Kategori kat);
EslesmeSonucu yerel_hafizada_eslestir(const Hafiza *h, const char *hucre);
const char *kategori_adi(Kategori kat);
const char *eslesme_turu_adi(EslesmeTuru tur);

/* ai_client.c (sadece ucretsiz / yerel secenekler: Ollama, GitHub Models ucretsiz katman, Gemini ucretsiz katman) */
void ai_ayarlarini_algila(ProgramAyar *ayar);
const char *ai_modu_adi(AiModu mod);
void json_metni_kacir(const char *giris, char *cikis, size_t max_len);
int json_content_ayristir(const char *yanit, char *cikis, size_t max_len);
int ai_toplu_coz(const ProgramAyar *ayar, YazilmayanKayit *liste, int adet);

/* csv.c */
char csv_ayirici_tespit_et(const char *dosya_yolu);
int csv_satir_ayristir(const char *satir, char ayirici, char hucreler[][MAX_HUCRE_LEN], int max_hucre);
void csv_hucre_yaz(void *fp_void, const char *hucre, char ayirici);
int csv_isle(Hafiza *h, const ProgramAyar *ayar, IslemIstatistik *ist);

#endif /* MENU_KALORI_H */
