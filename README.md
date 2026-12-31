# Menü Kalori Hesaplayıcı

Yemek menülerindeki (CSV / Excel) kalorileri yerel `menu.txt` veritabanı üzerinden otomatik hesaplayan, **Menü Oluştur** sayfasıyla sıfırdan dengeli aylık menü planlayabilen, sözlükte olmayan yemeklerin kalorisini ücretsiz kaynaklardan (Open Food Facts, Vikipedi, web ve çevrimdışı akıllı tahmin) araştırıp sözlüğe ekleyen ve **Günlük Liste** sekmesinden ayın bugünkü menüsünü yazdırabilen masaüstü ve web uygulaması.

- **Figma Tasarım Dosyası (Windows 11 & macOS UI):** https://www.figma.com/design/pRSgW3pmIyNltsiXZBFtP6

## Hemen İndir (Hazır Kurulum Dosyaları)

Derlenmiş `.exe` dosyası kaynak kod klasörüne (`windows/`) değil, otomatik olarak **GitHub Releases** bölümüne yüklenir. Doğrudan tek tıkla indirebilirsiniz:

- **Windows 11 / 10 (`MenuKalori.exe`):** https://github.com/batublbn/menu_kalorilendirme/releases/latest/download/MenuKalori.exe
- **macOS (`MenuKalori-Mac.zip`):** https://github.com/batublbn/menu_kalorilendirme/releases/latest/download/MenuKalori-Mac.zip
- **Kurulumsuz Web (`MenuKalori-Web.html`):** https://github.com/batublbn/menu_kalorilendirme/releases/latest/download/MenuKalori-Web.html
- **Tüm Sürüm Dosyaları (Releases):** https://github.com/batublbn/menu_kalorilendirme/releases/latest

## Klasör Yapısı

| Klasör / Dosya | Açıklama |
| --- | --- |
| `mac/` | **macOS** sürümü: tek komutluk Gatekeeper uyarısız kurulum (`kur_mac.sh`), yerel C motoru (`menu_kalori`), `Makefile`, testler ve başlatıcılar (`arayuz_baslat.command`, `kur_ve_calistir.command`) |
| `windows/` | **Windows 11** masaüstü uygulaması (Figma ile senkronize arayüz, Python + PyWebView, ücretsiz kalori araştırma motoru ve `.exe` derleyici) |
| `web/` | **Mac & Windows** için kurulum gerektirmeyen tek dosyalık çevrimdışı web sürümü (`index.html`) |
| `menu.txt` | Tüm sürümlerin ortak kullandığı yemek ve kalori veritabanı |

## Kurulum

Depoyu bilgisayarınıza indirin (**Code → Download ZIP** ile indirip klasöre çıkarın veya `git clone https://github.com/batublbn/menu_kalorilendirme.git` komutunu çalıştırın), ardından kullandığınız işletim sistemine göre aşağıdaki adımları izleyin:

### macOS (`mac/`) — Güvenlik Uyarısız Kurulum

macOS, internetten indirilen ücretsiz/imzasız `.command` veya çalıştırılabilir dosyalara karantina (`com.apple.quarantine`) etiketi eklediği için çift tıklandığında güvenlik uyarısı verebilir. Aşağıdaki tek komutluk yerel kurulum bu karantina etiketini temizler, uygulamayı kendi Mac'inizde yerel olarak imzalar ve **Uygulamalarım (`~/Applications/Menü Kalori.app`)** içine güvenlik uyarısız çalışan gerçek bir Mac uygulaması oluşturur:

1. Terminal'i açın, indirdiğiniz klasöre girip kurulum betiğini çalıştırın:
   ```bash
   cd ~/Downloads/menu_kalorilendirme-main
   bash mac/kur_mac.sh
   ```
   *(Eğer `git clone` ile indirdiyseniz `cd menu_kalorilendirme && bash mac/kur_mac.sh` yazmanız yeterlidir.)*
2. Kurulum bitince **Spotlight (`Cmd + Space`) → `Menü Kalori`** yazarak veya `~/Applications/Menü Kalori.app` uygulamasına çift tıklayarak **hiçbir güvenlik engeli olmadan** açabilirsiniz.
3. *(İsteğe bağlı — Terminal C motoru)*: `xcode-select --install` kuruluysa `kur_mac.sh` yerel `mac/menu_kalori` aracını da otomatik derleyip imzalar (`cd mac && ./menu_kalori`).

### Windows (`windows/`)

- **Hazır `.exe` ile kurulumsuz çalıştırma (Önerilen):**
  1. [MenuKalori.exe dosyasını doğrudan indirin](https://github.com/batublbn/menu_kalorilendirme/releases/latest/download/MenuKalori.exe) (veya sağ taraftaki **Releases** bölümünden indirin).
  2. İndirdiğiniz `MenuKalori.exe` dosyasına çift tıklayarak doğrudan çalıştırın (Python kurulumu gerekmez).

- **Bilgisayarda kaynak koddan `.exe` derleme:**
  1. [Python 3.9+](https://www.python.org/downloads/) kurun (kurulum ekranında **Add Python to PATH** seçeneğini işaretleyin).
  2. `windows/build_windows.bat` dosyasına çift tıklayın.
  3. İşlem tamamlandığında `windows/dist/MenuKalori.exe` dosyası oluşturulur; çift tıklayarak çalıştırabilirsiniz.
  - `.exe` üretmeden doğrudan çalıştırmak için Komut İstemi'nde:
    ```cmd
    cd windows
    python -m pip install -r requirements-windows.txt
    python app.py
    ```

### Kurulumsuz Tarayıcı Sürümü (Mac ve Windows)

Hiçbir kurulum veya güvenlik ayarı yapmadan kullanmak için `web/index.html` dosyasına çift tıklayıp Safari, Chrome veya Edge ile açmanız yeterlidir (işletim sisteminize göre Windows 11 veya macOS görünümünü otomatik seçer; **Ayarlar** sekmesinden manuel değiştirilebilir). `menu.txt` veya arayüz güncellendiğinde `python3 web/build_web.py` komutu ile `web/index.html` yeniden üretilebilir.

## Programı Kaldırma / Silme

Uygulama sisteme arka plan servisi veya kayıt defteri girdisi eklemez; aşağıdaki adımlarla bilgisayarınızdan tamamen silebilirsiniz:

- **macOS:**
  1. İndirdiğiniz proje klasörünü (`menu_kalorilendirme`) ve `~/Applications/Menü Kalori.app` uygulamasını Çöp Sepeti'ne taşıyıp silin.
  2. *(İsteğe bağlı)* Sadece derlenen ikili dosyayı temizlemek için `mac` klasöründe `make clean` çalıştırabilirsiniz.
- **Windows:**
  1. İndirdiğiniz `MenuKalori.exe` dosyasını veya proje klasörünü (`menu_kalorilendirme`) silin.
  2. `.exe` sürümünü kullandıysanız ve düzenlenmiş sözlük verisini de tamamen kaldırmak istiyorsanız `Win + R` tuşlarına basıp `%APPDATA%` yazın, açılan klasördeki `MenuKalori` klasörünü silin.
  3. *(İsteğe bağlı)* Kaynak koddan derlerken kurulan Python paketlerini kaldırmak için Komut İstemi'nde `python -m pip uninstall pywebview pyinstaller` komutunu çalıştırabilirsiniz.
- **Tarayıcı Sürümü (`web/index.html`):**
  - `web/index.html` dosyasını silmeniz yeterlidir. Tarayıcıda saklanan özel sözlük, menü taslağı ve tema ayarlarını da silmek isterseniz tarayıcınızın site verilerini temizleyebilirsiniz.
