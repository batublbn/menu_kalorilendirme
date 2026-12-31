#define _POSIX_C_SOURCE 200809L

#include "menu_kalori.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define GITHUB_MODELS_URL "https://models.inference.ai.azure.com/chat/completions"
#define GEMINI_OPENAI_URL "https://generativelanguage.googleapis.com/v1beta/openai/chat/completions"
#define DEFAULT_OLLAMA_HOST "http://localhost:11434"
#define DEFAULT_OLLAMA_MODEL "llama3.2"
#define DEFAULT_GITHUB_MODEL "gpt-4o-mini"
#define DEFAULT_GEMINI_MODEL "gemini-2.0-flash"

const char *ai_modu_adi(AiModu mod) {
    switch (mod) {
        case AI_MOD_OLLAMA: return "Ollama (Yerel / Ucretsiz)";
        case AI_MOD_GITHUB_FREE: return "GitHub Models (Ucretsiz Katman)";
        case AI_MOD_GEMINI_FREE: return "Google Gemini (Ucretsiz Katman)";
        case AI_MOD_OTOMATIK: return "Otomatik Ucretsiz Arastirma";
        case AI_MOD_YOK:
        default: return "Kapali (Yalnizca Yerel menu.txt)";
    }
}

void ai_ayarlarini_algila(ProgramAyar *ayar) {
    if (ayar->ai_devre_disi) {
        ayar->ai_modu = AI_MOD_YOK;
        return;
    }

    const char *env_model = getenv("AI_MODEL");
    const char *ollama_host = getenv("OLLAMA_HOST");
    const char *ollama_model = getenv("OLLAMA_MODEL");
    const char *github_token = getenv("GITHUB_TOKEN");
    const char *gemini_key = getenv("GEMINI_API_KEY");

    if (ayar->ollama_host[0] == '\0') {
        strncpy(ayar->ollama_host,
                (ollama_host && ollama_host[0]) ? ollama_host : DEFAULT_OLLAMA_HOST,
                sizeof(ayar->ollama_host) - 1);
        ayar->ollama_host[sizeof(ayar->ollama_host) - 1] = '\0';
    }

    /* Kullanici CLI'dan --ollama verdiyse oncelik yerel Ollama'da */
    if (ayar->ai_modu == AI_MOD_OLLAMA) {
        if (ayar->ai_model[0] == '\0') {
            const char *m = (ollama_model && ollama_model[0]) ? ollama_model
                          : ((env_model && env_model[0]) ? env_model : DEFAULT_OLLAMA_MODEL);
            strncpy(ayar->ai_model, m, sizeof(ayar->ai_model) - 1);
            ayar->ai_model[sizeof(ayar->ai_model) - 1] = '\0';
        }
        return;
    }

    /* Otomatik algilama: once yerel ucretsiz Ollama, sonra ucretsiz bulut katmanlari, yoksa tamamen cevrimdisi */
    if (ollama_model && ollama_model[0] != '\0') {
        ayar->ai_modu = AI_MOD_OLLAMA;
        if (ayar->ai_model[0] == '\0') {
            strncpy(ayar->ai_model, ollama_model, sizeof(ayar->ai_model) - 1);
            ayar->ai_model[sizeof(ayar->ai_model) - 1] = '\0';
        }
    } else if (github_token && github_token[0] != '\0') {
        ayar->ai_modu = AI_MOD_GITHUB_FREE;
        if (ayar->ai_model[0] == '\0') {
            const char *m = (env_model && env_model[0]) ? env_model : DEFAULT_GITHUB_MODEL;
            strncpy(ayar->ai_model, m, sizeof(ayar->ai_model) - 1);
            ayar->ai_model[sizeof(ayar->ai_model) - 1] = '\0';
        }
    } else if (gemini_key && gemini_key[0] != '\0') {
        ayar->ai_modu = AI_MOD_GEMINI_FREE;
        if (ayar->ai_model[0] == '\0') {
            const char *m = (env_model && env_model[0]) ? env_model : DEFAULT_GEMINI_MODEL;
            strncpy(ayar->ai_model, m, sizeof(ayar->ai_model) - 1);
            ayar->ai_model[sizeof(ayar->ai_model) - 1] = '\0';
        }
    } else {
        ayar->ai_modu = AI_MOD_OTOMATIK;
        if (ayar->ai_model[0] == '\0') {
            strncpy(ayar->ai_model, "Open Food Facts + Akilli Tahmin", sizeof(ayar->ai_model) - 1);
            ayar->ai_model[sizeof(ayar->ai_model) - 1] = '\0';
        }
    }
}

void json_metni_kacir(const char *giris, char *cikis, size_t max_len) {
    if (max_len == 0) return;
    size_t j = 0;

    for (size_t i = 0; giris[i] != '\0' && j + 2 < max_len; i++) {
        unsigned char c = (unsigned char)giris[i];
        if (c == '"' || c == '\\') {
            cikis[j++] = '\\';
            cikis[j++] = (char)c;
        } else if (c == '\n') {
            cikis[j++] = '\\';
            cikis[j++] = 'n';
        } else if (c == '\r') {
            cikis[j++] = '\\';
            cikis[j++] = 'r';
        } else if (c == '\t') {
            cikis[j++] = '\\';
            cikis[j++] = 't';
        } else if (c < 0x20) {
            /* Diger kontrol karakterlerini atla */
            continue;
        } else {
            cikis[j++] = (char)c;
        }
    }
    cikis[j] = '\0';
}

int json_content_ayristir(const char *yanit, char *cikis, size_t max_len) {
    if (yanit == NULL || cikis == NULL || max_len == 0) return 0;
    cikis[0] = '\0';

    /* API hata yaniti kontrolu */
    if (strstr(yanit, "\"error\"") != NULL && strstr(yanit, "\"content\"") == NULL) {
        return 0;
    }

    const char *pos = strstr(yanit, "\"content\"");
    if (pos == NULL) return 0;

    const char *p = strchr(pos + 9, ':');
    if (p == NULL) return 0;
    p++;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p != '"') return 0;
    p++;

    size_t j = 0;
    while (*p && j + 1 < max_len) {
        if (*p == '\\' && *(p + 1) != '\0') {
            p++;
            switch (*p) {
                case 'n': cikis[j++] = '\n'; break;
                case 'r': cikis[j++] = '\r'; break;
                case 't': cikis[j++] = '\t'; break;
                case '"': cikis[j++] = '"'; break;
                case '\\': cikis[j++] = '\\'; break;
                case '/': cikis[j++] = '/'; break;
                default: cikis[j++] = *p; break;
            }
            p++;
        } else if (*p == '"') {
            break;
        } else {
            cikis[j++] = *p++;
        }
    }
    cikis[j] = '\0';

    while (j > 0 && isspace((unsigned char)cikis[j - 1])) {
        cikis[--j] = '\0';
    }
    return j > 0;
}

static int gecici_dosya_olustur(char *sablon, FILE **fp_out) {
    int fd = mkstemp(sablon);
    if (fd < 0) return 0;
    (void)fchmod(fd, 0600);
    FILE *fp = fdopen(fd, "w");
    if (fp == NULL) {
        close(fd);
        unlink(sablon);
        return 0;
    }
    *fp_out = fp;
    return 1;
}

static int ai_http_istek_at(const ProgramAyar *ayar, const char *prompt, char *yanit, size_t yanit_boyut) {
    char req_path[] = "/tmp/menu_kalori_req_XXXXXX";
    char cfg_path[] = "/tmp/menu_kalori_cfg_XXXXXX";
    FILE *req_fp = NULL;
    FILE *cfg_fp = NULL;

    if (!gecici_dosya_olustur(req_path, &req_fp)) return 0;
    if (!gecici_dosya_olustur(cfg_path, &cfg_fp)) {
        fclose(req_fp);
        unlink(req_path);
        return 0;
    }

    char escaped_prompt[8192];
    char escaped_model[256];
    json_metni_kacir(prompt, escaped_prompt, sizeof(escaped_prompt));
    json_metni_kacir(ayar->ai_model, escaped_model, sizeof(escaped_model));

    char url[512];
    const char *auth_token = NULL;

    if (ayar->ai_modu == AI_MOD_OLLAMA) {
        snprintf(url, sizeof(url), "%s/api/chat", ayar->ollama_host);
        fprintf(req_fp,
                "{\"model\":\"%s\",\"stream\":false,\"options\":{\"temperature\":0},"
                "\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}]}",
                escaped_model, escaped_prompt);
    } else if (ayar->ai_modu == AI_MOD_GITHUB_FREE) {
        snprintf(url, sizeof(url), "%s", GITHUB_MODELS_URL);
        auth_token = getenv("GITHUB_TOKEN");
        fprintf(req_fp,
                "{\"model\":\"%s\",\"temperature\":0,"
                "\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}]}",
                escaped_model, escaped_prompt);
    } else if (ayar->ai_modu == AI_MOD_GEMINI_FREE) {
        snprintf(url, sizeof(url), "%s", GEMINI_OPENAI_URL);
        auth_token = getenv("GEMINI_API_KEY");
        fprintf(req_fp,
                "{\"model\":\"%s\",\"temperature\":0,"
                "\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}]}",
                escaped_model, escaped_prompt);
    } else {
        fclose(req_fp);
        fclose(cfg_fp);
        unlink(req_path);
        unlink(cfg_path);
        return 0;
    }
    fclose(req_fp);

    /* Token ve URL'yi shell argumani yerine 0600 izinli curl config dosyasina yaz */
    fprintf(cfg_fp, "silent\n");
    fprintf(cfg_fp, "show-error\n");
    fprintf(cfg_fp, "max-time = 30\n");
    fprintf(cfg_fp, "request = \"POST\"\n");
    fprintf(cfg_fp, "url = \"%s\"\n", url);
    fprintf(cfg_fp, "header = \"Content-Type: application/json\"\n");
    if (auth_token && auth_token[0] != '\0') {
        fprintf(cfg_fp, "header = \"Authorization: Bearer %s\"\n", auth_token);
    }
    fprintf(cfg_fp, "data = \"@%s\"\n", req_path);
    fclose(cfg_fp);

    char komut[512];
    snprintf(komut, sizeof(komut), "curl -K %s", cfg_path);

    FILE *pipe = popen(komut, "r");
    if (pipe == NULL) {
        unlink(req_path);
        unlink(cfg_path);
        return 0;
    }

    yanit[0] = '\0';
    size_t toplam = 0;
    char tampon[512];
    while (fgets(tampon, sizeof(tampon), pipe) != NULL) {
        size_t n = strlen(tampon);
        if (toplam + n < yanit_boyut - 1) {
            memcpy(yanit + toplam, tampon, n);
            toplam += n;
            yanit[toplam] = '\0';
        }
    }

    int status = pclose(pipe);
    unlink(req_path);
    unlink(cfg_path);

    if (ayar->debug) {
        printf("\n[DEBUG AI HAM YANIT (exit=%d)]: %s\n", status, yanit);
    }
    return (status == 0 && toplam > 0);
}

static int toplu_yanit_uygula(const char *icerik, YazilmayanKayit *liste, int baslangic, int adet) {
    char kopya[8192];
    strncpy(kopya, icerik, sizeof(kopya) - 1);
    kopya[sizeof(kopya) - 1] = '\0';

    int cozulen = 0;
    char *satir = kopya;
    while (satir && *satir) {
        char *sonraki = strchr(satir, '\n');
        if (sonraki) *sonraki = '\0';

        char *p1 = strchr(satir, '|');
        char *p2 = p1 ? strchr(p1 + 1, '|') : NULL;
        char *p3 = p2 ? strchr(p2 + 1, '|') : NULL;

        if (p1 && p2 && p3) {
            *p1 = '\0';
            *p2 = '\0';
            *p3 = '\0';

            int idx = atoi(satir) - 1;
            char ad_temiz[MAX_HUCRE_LEN];
            bosluklari_temizle(p1 + 1, ad_temiz, sizeof(ad_temiz));
            const char *kat_str = p2 + 1;
            int kalori = atoi(p3 + 1);

            if (idx >= 0 && idx < adet && kalori > 0 && kalori <= 1000 &&
                !icerir_mi(ad_temiz, "YOK") && strlen(ad_temiz) >= 3) {
                YazilmayanKayit *kayit = &liste[baslangic + idx];
                strncpy(kayit->duzeltilmis, ad_temiz, sizeof(kayit->duzeltilmis) - 1);
                kayit->duzeltilmis[sizeof(kayit->duzeltilmis) - 1] = '\0';
                kayit->kalori = kalori;
                if (icerir_mi(kat_str, "CORBA")) kayit->kategori = KAT_CORBA;
                else if (icerir_mi(kat_str, "YARDIMCI")) kayit->kategori = KAT_YARDIMCI;
                else kayit->kategori = KAT_ANA;
                kayit->cozuldu = 1;
                cozulen++;
            }
        }

        if (!sonraki) break;
        satir = sonraki + 1;
    }
    return cozulen;
}

static void url_encode_sorgu(const char *giris, char *cikis, size_t max_len) {
    static const char hex[] = "0123456789ABCDEF";
    size_t j = 0;
    for (size_t i = 0; giris[i] != '\0' && j + 4 < max_len; i++) {
        unsigned char c = (unsigned char)giris[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.') {
            cikis[j++] = (char)c;
        } else if (c == ' ') {
            cikis[j++] = '+';
        } else {
            cikis[j++] = '%';
            cikis[j++] = hex[(c >> 4) & 0x0F];
            cikis[j++] = hex[c & 0x0F];
        }
    }
    cikis[j] = '\0';
}

static int c_kural_tahmin_et(const char *orijinal, Kategori *kat_out) {
    char norm[MAX_HUCRE_LEN];
    char acik[MAX_HUCRE_LEN];
    metni_normalize_et(orijinal, norm, sizeof(norm));
    kisaltmalari_ac(norm, acik, sizeof(acik));

    Kategori kat = KAT_ANA;
    int kcal = 135;

    if (strstr(acik, "corba") || strstr(acik, "tarhana") || strstr(acik, "ezogelin") ||
        strstr(acik, "yayla") || strstr(acik, "yuvalama")) {
        kat = KAT_CORBA;
        kcal = (strstr(acik, "kremali") || strstr(acik, "iskembe") || strstr(acik, "paca") ||
                strstr(acik, "dugun") || strstr(acik, "yuvalama")) ? 95 : 68;
    } else if (strstr(acik, "salata") || strstr(acik, "coban") || strstr(acik, "sogus") || strstr(acik, "tursu")) {
        kat = KAT_YARDIMCI;
        if (strstr(acik, "sezar")) kcal = 115;
        else if (strstr(acik, "rus") || strstr(acik, "amerikan") || strstr(acik, "patates") || strstr(acik, "makarna")) kcal = 135;
        else if (strstr(acik, "tavuk") || strstr(acik, "ton") || strstr(acik, "peynir") || strstr(acik, "ceviz")) kcal = 95;
        else kcal = 45;
    } else if (strstr(acik, "cacik") || strstr(acik, "ayran") || strstr(acik, "komposto") || strstr(acik, "hosaf")) {
        kat = KAT_YARDIMCI; kcal = 55;
    } else if (strstr(acik, "meyve") || strstr(acik, "elma") || strstr(acik, "armut") || strstr(acik, "portakal") ||
               strstr(acik, "karpuz") || strstr(acik, "kavun") || strstr(acik, "muz") || strstr(acik, "cilek")) {
        kat = KAT_YARDIMCI; kcal = 60;
    } else if (strstr(acik, "yogurt")) {
        kat = KAT_YARDIMCI; kcal = 65;
    } else if (strstr(acik, "baklava") || strstr(acik, "kadayif") || strstr(acik, "tulumba") ||
               strstr(acik, "revani") || strstr(acik, "lokma") || strstr(acik, "kunefe") || strstr(acik, "helva") || strstr(acik, "sekerpare")) {
        kat = KAT_YARDIMCI; kcal = 315;
    } else if (strstr(acik, "profiterol") || strstr(acik, "tiramisu") || strstr(acik, "cheesecake") ||
               strstr(acik, "pasta") || strstr(acik, "brownie") || strstr(acik, "ekler")) {
        kat = KAT_YARDIMCI; kcal = 275;
    } else if (strstr(acik, "sutlac") || strstr(acik, "kazandibi") || strstr(acik, "muhallebi") ||
               strstr(acik, "trilece") || strstr(acik, "puding") || strstr(acik, "asure") || strstr(acik, "gullac")) {
        kat = KAT_YARDIMCI; kcal = 165;
    } else if (strstr(acik, "tatli") || strstr(acik, "kek") || strstr(acik, "kurabiye")) {
        kat = KAT_YARDIMCI; kcal = 240;
    } else if (strstr(acik, "borek") || strstr(acik, "gozleme") || strstr(acik, "pide") ||
               strstr(acik, "pizza") || strstr(acik, "manti") || strstr(acik, "lahmacun") || strstr(acik, "siron")) {
        kat = KAT_YARDIMCI; kcal = 245;
    } else if (strstr(acik, "pilav") || strstr(acik, "makarna") || strstr(acik, "eriste") ||
               strstr(acik, "spagetti") || strstr(acik, "bulgur") || strstr(acik, "kuskus")) {
        kat = KAT_YARDIMCI; kcal = 165;
    } else if (strstr(acik, "kisir") || strstr(acik, "humus")) {
        kat = KAT_YARDIMCI; kcal = 165;
    } else if (strstr(acik, "piyaz") || strstr(acik, "haydari") || strstr(acik, "pure")) {
        kat = KAT_YARDIMCI; kcal = 115;
    } else if (strstr(acik, "doner") || strstr(acik, "iskender") || strstr(acik, "kebap") ||
               strstr(acik, "kofte") || strstr(acik, "biftek") || strstr(acik, "pirzola") ||
               strstr(acik, "kavurma") || strstr(acik, "tandir") || strstr(acik, "ciger")) {
        kat = KAT_ANA; kcal = 225;
    } else if (strstr(acik, "etli") || strstr(acik, "kiymali") || strstr(acik, "kusbasi") ||
               strstr(acik, "karniyarik") || strstr(acik, "musakka") || strstr(acik, "hunkar")) {
        kat = KAT_ANA; kcal = 165;
    } else if (strstr(acik, "tavuk") || strstr(acik, "pilic") || strstr(acik, "baget") ||
               strstr(acik, "kanat") || strstr(acik, "snitzel") || strstr(acik, "hindi") || strstr(acik, "sote")) {
        kat = KAT_ANA; kcal = 175;
    } else if (strstr(acik, "balik") || strstr(acik, "somon") || strstr(acik, "levrek") ||
               strstr(acik, "cupra") || strstr(acik, "hamsi") || strstr(acik, "ton")) {
        kat = KAT_ANA; kcal = 170;
    } else if (strstr(acik, "fasulye") || strstr(acik, "nohut") || strstr(acik, "barbunya") ||
               strstr(acik, "mercimek") || strstr(acik, "bezelye")) {
        kat = KAT_ANA; kcal = 140;
    } else if (strstr(acik, "dolma") || strstr(acik, "sarma") || strstr(acik, "imambayildi")) {
        kat = KAT_ANA; kcal = 135;
    } else if (strstr(acik, "ispanak") || strstr(acik, "pirasa") || strstr(acik, "kabak") ||
               strstr(acik, "patlican") || strstr(acik, "karnabahar") || strstr(acik, "brokoli") ||
               strstr(acik, "bamya") || strstr(acik, "semizotu") || strstr(acik, "kereviz") ||
               strstr(acik, "enginar") || strstr(acik, "turlu")) {
        kat = KAT_ANA; kcal = 95;
    }

    if (!strstr(acik, "salata")) {
        if (strstr(acik, "kizartma") || strstr(acik, "pane")) kcal += 40;
        if (strstr(acik, "kremali") || strstr(acik, "kasarli") || strstr(acik, "tereyagli") || strstr(acik, "besamel")) kcal += 25;
        if (strstr(acik, "zeytinyagli") || strstr(acik, "soslu")) kcal += 15;
        if (strstr(acik, "haslama") || strstr(acik, "buharda") || strstr(acik, "diyet")) kcal -= 15;
    }

    int alt = (kat == KAT_CORBA) ? 35 : (kat == KAT_YARDIMCI ? 20 : 70);
    int ust = (kat == KAT_CORBA) ? 160 : (kat == KAT_YARDIMCI ? 420 : 380);
    if (kcal < alt) kcal = alt;
    if (kcal > ust) kcal = ust;
    kcal = ((kcal + 2) / 5) * 5;

    *kat_out = kat;
    return kcal;
}

static int open_food_facts_sorgula(const char *yemek_adi, Kategori kat) {
    char enc[512];
    url_encode_sorgu(yemek_adi, enc, sizeof(enc));

    char cfg_path[] = "/tmp/menu_kalori_off_XXXXXX";
    FILE *cfg_fp = NULL;
    if (!gecici_dosya_olustur(cfg_path, &cfg_fp)) return -1;

    fprintf(cfg_fp, "silent\n");
    fprintf(cfg_fp, "max-time = 4\n");
    fprintf(cfg_fp, "connect-timeout = 2\n");
    fprintf(cfg_fp, "user-agent = \"MenuKaloriCLI/1.0\"\n");
    fprintf(cfg_fp, "url = \"https://tr.openfoodfacts.org/cgi/search.pl?search_terms=%s&search_simple=1&action=process&json=1&page_size=4&fields=product_name,nutriments\"\n", enc);
    fclose(cfg_fp);

    char komut[512];
    snprintf(komut, sizeof(komut), "curl -K %s 2>/dev/null", cfg_path);
    FILE *pipe = popen(komut, "r");
    if (!pipe) {
        unlink(cfg_path);
        return -1;
    }

    char yanit[16384];
    size_t toplam = 0;
    char buf[512];
    while (fgets(buf, sizeof(buf), pipe) != NULL) {
        size_t n = strlen(buf);
        if (toplam + n < sizeof(yanit) - 1) {
            memcpy(yanit + toplam, buf, n);
            toplam += n;
            yanit[toplam] = '\0';
        }
    }
    int status = pclose(pipe);
    unlink(cfg_path);

    if (status != 0 || toplam == 0) return -1;

    int alt = (kat == KAT_CORBA) ? 35 : (kat == KAT_YARDIMCI ? 20 : 70);
    int ust = (kat == KAT_CORBA) ? 160 : (kat == KAT_YARDIMCI ? 420 : 380);

    const char *p = yanit;
    int toplam_kcal = 0;
    int adet = 0;
    while ((p = strstr(p, "\"energy-kcal_100g\"")) != NULL && adet < 4) {
        p = strchr(p + 18, ':');
        if (!p) break;
        p++;
        while (*p && isspace((unsigned char)*p)) p++;
        double val = atof(p);
        int iv = (int)(val + 0.5);
        if (iv >= alt && iv <= ust) {
            toplam_kcal += iv;
            adet++;
        }
    }

    return (adet > 0) ? (toplam_kcal / adet) : -1;
}

static int otomatik_arastir_ve_coz(const ProgramAyar *ayar, YazilmayanKayit *liste, int adet) {
    int cozulen = 0;
    for (int i = 0; i < adet; i++) {
        if (liste[i].cozuldu) continue;
        Kategori kat = KAT_ANA;
        int tahmin = c_kural_tahmin_et(liste[i].orijinal, &kat);
        int off_kcal = open_food_facts_sorgula(liste[i].orijinal, kat);
        int final_kcal = (off_kcal > 0) ? off_kcal : tahmin;

        bosluklari_temizle(liste[i].orijinal, liste[i].duzeltilmis, sizeof(liste[i].duzeltilmis));
        liste[i].kalori = final_kcal;
        liste[i].kategori = kat;
        liste[i].cozuldu = 1;
        cozulen++;

        if (ayar->debug) {
            printf("  [DEBUG Arastirma] '%s' -> %d kcal (%s)\n",
                   liste[i].orijinal, final_kcal,
                   off_kcal > 0 ? "Open Food Facts" : "Akilli Tahmin");
        }
    }
    return cozulen;
}

int ai_toplu_coz(const ProgramAyar *ayar, YazilmayanKayit *liste, int adet) {
    if (ayar->ai_modu == AI_MOD_YOK || adet <= 0) return 0;

    if (ayar->ai_modu == AI_MOD_OTOMATIK) {
        return otomatik_arastir_ve_coz(ayar, liste, adet);
    }

    int toplam_cozulen = 0;
    const int paket_boyutu = 15;

    for (int bas = 0; bas < adet; bas += paket_boyutu) {
        int mevcut_adet = (adet - bas < paket_boyutu) ? (adet - bas) : paket_boyutu;

        char prompt[6144];
        int yazilan = snprintf(prompt, sizeof(prompt),
            "Asagidaki Turk yemek listesini analiz et. Kisaltma veya yazim hatasi varsa "
            "standart Turkce yemek adini yaz, kategorisini (CORBA, YARDIMCI veya ANA) "
            "ve 100 gramlik ortalama kalorisini belirle.\n"
            "Her satir icin SADECE 'NO|DUZELTILMIS_AD|KATEGORI|KALORI' formatinda yanit ver.\n"
            "Yemek degilse 'NO|YOK|YOK|0' yaz. Baska aciklama ekleme.\n\n");

        for (int i = 0; i < mevcut_adet && yazilan < (int)sizeof(prompt) - 300; i++) {
            yazilan += snprintf(prompt + yazilan, sizeof(prompt) - (size_t)yazilan,
                                "%d. %s\n", i + 1, liste[bas + i].orijinal);
        }

        char yanit[16384];
        if (!ai_http_istek_at(ayar, prompt, yanit, sizeof(yanit))) {
            printf("Uyari: LLM istegi basarisiz oldu (%s). Ucretsiz otomatik arastirmaya geciliyor...\n",
                   ai_modu_adi(ayar->ai_modu));
            break;
        }

        char icerik[8192];
        if (!json_content_ayristir(yanit, icerik, sizeof(icerik))) {
            printf("Uyari: AI yaniti ayristirilamadi (%s). Otomatik arastirmaya geciliyor...\n",
                   ai_modu_adi(ayar->ai_modu));
            continue;
        }

        toplam_cozulen += toplu_yanit_uygula(icerik, liste, bas, mevcut_adet);
    }

    /* LLM tarafindan cozulemeyen kaldiysa ucretsiz otomatik arastirma yedegi ile tamamla */
    toplam_cozulen += otomatik_arastir_ve_coz(ayar, liste, adet);
    return toplam_cozulen;
}
