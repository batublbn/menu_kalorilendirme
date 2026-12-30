#include "menu_kalori.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void yardim_yazdir(const char *prog) {
    printf("Kullanim: %s [girdi.csv] [secenekler]\n\n", prog);
    printf("Secenekler:\n");
    printf("  -o, --output <dosya>   Cikti CSV yolu (varsayilan: kalorili_aylik_menu.csv)\n");
    printf("  -m, --menu <dosya>     Yerel hafiza dosyasi (varsayilan: menu.txt)\n");
    printf("  --no-ai                Sadece yerel menu.txt ile calis (cevrimdisi)\n");
    printf("  --ollama [model]       Yerel ucretsiz Ollama kullan (varsayilan: llama3.2)\n");
    printf("  --report               Gunluk kalori ozeti raporunu yazdir\n");
    printf("  --dry-run              Cikti ve menu.txt dosyalarini degistirmeden test et\n");
    printf("  --debug                Detayli eslesme ve AI yanit gunluklerini goster\n");
    printf("  -h, --help             Bu yardim mesajini goster\n\n");
    printf("Not: Ucretli API gerektirmez. Varsayilan olarak tamamen yerel/cevrimdisi calisir.\n");
    printf("     Istege bagli ucretsiz AI icin: --ollama, GITHUB_TOKEN veya GEMINI_API_KEY.\n");
}

int main(int argc, char *argv[]) {
    ProgramAyar ayar;
    memset(&ayar, 0, sizeof(ayar));
    strncpy(ayar.cikis_yolu, "kalorili_aylik_menu.csv", sizeof(ayar.cikis_yolu) - 1);
    strncpy(ayar.hafiza_yolu, "menu.txt", sizeof(ayar.hafiza_yolu) - 1);
    int ozel_menu_verildi = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            yardim_yazdir(argv[0]);
            return 0;
        } else if ((strcmp(argv[i], "-o") == 0 || strcmp(argv[i], "--output") == 0) && i + 1 < argc) {
            strncpy(ayar.cikis_yolu, argv[++i], sizeof(ayar.cikis_yolu) - 1);
            ayar.cikis_yolu[sizeof(ayar.cikis_yolu) - 1] = '\0';
        } else if ((strcmp(argv[i], "-m") == 0 || strcmp(argv[i], "--menu") == 0) && i + 1 < argc) {
            strncpy(ayar.hafiza_yolu, argv[++i], sizeof(ayar.hafiza_yolu) - 1);
            ayar.hafiza_yolu[sizeof(ayar.hafiza_yolu) - 1] = '\0';
            ozel_menu_verildi = 1;
        } else if (strcmp(argv[i], "--no-ai") == 0) {
            ayar.ai_devre_disi = 1;
        } else if (strcmp(argv[i], "--ollama") == 0) {
            ayar.ai_modu = AI_MOD_OLLAMA;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                strncpy(ayar.ai_model, argv[++i], sizeof(ayar.ai_model) - 1);
                ayar.ai_model[sizeof(ayar.ai_model) - 1] = '\0';
            }
        } else if (strcmp(argv[i], "--report") == 0) {
            ayar.rapor_goster = 1;
        } else if (strcmp(argv[i], "--dry-run") == 0) {
            ayar.kuru_calistir = 1;
        } else if (strcmp(argv[i], "--debug") == 0) {
            ayar.debug = 1;
        } else if (argv[i][0] == '-') {
            printf("Hata: Bilinmeyen secenek -> %s\n\n", argv[i]);
            yardim_yazdir(argv[0]);
            return 1;
        } else if (ayar.giris_yolu[0] == '\0') {
            strncpy(ayar.giris_yolu, argv[i], sizeof(ayar.giris_yolu) - 1);
            ayar.giris_yolu[sizeof(ayar.giris_yolu) - 1] = '\0';
        } else {
            printf("Hata: Fazla arguman -> %s\n", argv[i]);
            return 1;
        }
    }

    ai_ayarlarini_algila(&ayar);

    if (!ozel_menu_verildi && access(ayar.hafiza_yolu, R_OK) != 0 && access("../menu.txt", R_OK) == 0) {
        strncpy(ayar.hafiza_yolu, "../menu.txt", sizeof(ayar.hafiza_yolu) - 1);
        ayar.hafiza_yolu[sizeof(ayar.hafiza_yolu) - 1] = '\0';
    }

    Hafiza hafiza;
    if (!hafizayi_yukle(&hafiza, ayar.hafiza_yolu)) {
        printf("Uyari: '%s' okunamadi, bos hafiza ile devam ediliyor.\n", ayar.hafiza_yolu);
    }

    printf("=== Menu Kalori Hesaplayici ===\n");
    printf("- Yerel hafiza : %d yemek (%s)\n", hafiza.boyut, ayar.hafiza_yolu);
    printf("- AI modu      : %s%s%s\n",
           ai_modu_adi(ayar.ai_modu),
           ayar.ai_modu != AI_MOD_YOK ? " / " : "",
           ayar.ai_modu != AI_MOD_YOK ? ayar.ai_model : "");
    if (ayar.kuru_calistir) {
        printf("- Calisma modu : DRY-RUN (dosya yazilmayacak)\n");
    }
    printf("\n");

    if (ayar.giris_yolu[0] == '\0') {
        printf("Excel (CSV) dosyasini Terminal penceresine surukleyip birakin ve Enter'a basin:\n> ");
        if (fgets(ayar.giris_yolu, sizeof(ayar.giris_yolu), stdin) == NULL) {
            return 1;
        }
        macos_dosya_yolunu_temizle(ayar.giris_yolu);
    }

    if (ayar.giris_yolu[0] == '\0') {
        printf("Hata: Giris dosyasi belirtilmedi.\n");
        return 1;
    }

    IslemIstatistik ist;
    if (!csv_isle(&hafiza, &ayar, &ist)) {
        return 1;
    }

    printf("\nIslem tamamlandi!\n");
    printf("- Tam eslesme          : %d\n", ist.tam_eslesme);
    printf("- Kisaltma eslesme     : %d\n", ist.kisaltma_eslesme);
    printf("- Kelime eslesme       : %d\n", ist.kelime_eslesme);
    printf("- Benzerlik (yazim)    : %d\n", ist.levenshtein_eslesme);
    if (ist.ai_eslesme > 0) {
        printf("- AI ile cozulen       : %d\n", ist.ai_eslesme);
    }
    if (ist.zaten_kalorili > 0) {
        printf("- Zaten kalorili (at.) : %d\n", ist.zaten_kalorili);
    }
    printf("- Toplam yazilan yemek : %d\n", ist.toplam_eslesen);
    if (ist.dusuk_guven_sayisi > 0) {
        printf("- Inceleme onerisi     : %d\n", ist.dusuk_guven_sayisi);
    }
    if (!ayar.kuru_calistir) {
        printf("- Cikti dosyasi        : %s\n", ayar.cikis_yolu);
    }

    if (ist.bulunamayan == 0) {
        printf("\nTum yemeklerin kalorisi basariyla islendi.\n");
    }

    return 0;
}
