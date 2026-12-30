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
        ayar->ai_modu = AI_MOD_YOK;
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

int ai_toplu_coz(const ProgramAyar *ayar, YazilmayanKayit *liste, int adet) {
    if (ayar->ai_modu == AI_MOD_YOK || adet <= 0) return 0;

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
            printf("Uyari: AI istegi basarisiz oldu (%s). Yerel sonuclar korunuyor.\n",
                   ai_modu_adi(ayar->ai_modu));
            break;
        }

        char icerik[8192];
        if (!json_content_ayristir(yanit, icerik, sizeof(icerik))) {
            printf("Uyari: AI yaniti ayristirilamadi (%s).\n", ai_modu_adi(ayar->ai_modu));
            continue;
        }

        toplam_cozulen += toplu_yanit_uygula(icerik, liste, bas, mevcut_adet);
    }

    return toplam_cozulen;
}
