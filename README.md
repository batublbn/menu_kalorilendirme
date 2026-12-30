# Menü Kalori Hesaplayıcı

Yemek menülerindeki (CSV / Excel) kalorileri yerel `menu.txt` veritabanı üzerinden otomatik hesaplayan, sözlükte bulunmayan yemeklerin kalorisini ücretsiz kaynaklardan (Open Food Facts, Vikipedi, web ve çevrimdışı akıllı tahmin) araştırıp sözlüğe ekleyen ve **Günlük Liste** sekmesinden ayın bugünkü menüsünü yazdırabilen masaüstü ve web uygulaması.

- **Figma Tasarım Dosyası (Windows 11 & macOS UI):** https://www.figma.com/design/pRSgW3pmIyNltsiXZBFtP6

## Klasör Yapısı

| Klasör / Dosya | Açıklama |
| --- | --- |
| `mac/` | **macOS** sürümü: C terminal motoru (`menu_kalori`), `Makefile`, testler, terminal başlatıcısı (`kur_ve_calistir.command`) ve macOS arayüz başlatıcısı (`arayuz_baslat.command`) |
| `windows/` | **Windows 11** masaüstü uygulaması (Figma ile senkronize arayüz, Python + PyWebView ve `.exe` derleyici) |
| `web/` | **Mac & Windows** için kurulum gerektirmeyen tek dosyalık çevrimdışı web sürümü (`index.html`) |
| `menu.txt` | Tüm sürümlerin ortak kullandığı yemek ve kalori veritabanı |

## Kurulum

Depoyu bilgisayarınıza indirin (**Code → Download ZIP** ile indirip klasöre çıkarın veya `git clone https://github.com/batublbn/menu_kalorilendirme.git` komutunu çalıştırın), ardından kullandığınız işletim sistemine göre aşağıdaki adımları izleyin:

### macOS (`mac/`)

- **Grafik Arayüz (Figma macOS Tasarımı):**
  1. `mac/arayuz_baslat.command` dosyasına çift tıklayın (veya Terminal'de `python3 windows/app.py --platform macos` çalıştırın).
  2. Uygulama macOS birleşik araç çubuğu ve kenar çubuğu görünümüyle otomatik açılır; `Cmd+O` ile menü seçebilir, `Cmd+F` ile sözlükte arama yapabilirsiniz.
- **Terminal / C Uygulaması (`menu_kalori`):**
  1. Bilgisayarınızda derleyici araçları kurulu değilse Terminal'de bir kez çalıştırın:
     ```bash
     xcode-select --install
     ```
  2. `mac/kur_ve_calistir.command` dosyasına çift tıklayın **veya** Terminal üzerinden derleyip başlatın:
     ```bash
     cd mac
     make
     ./menu_kalori
     ```
  3. CSV dosyanızı Terminal penceresine sürükleyip bırakın ve `Enter` tuşuna basın (`make test` ile testleri çalıştırabilirsiniz).

### Windows (`windows/`)

- **Hazır `.exe` ile kurulumsuz çalıştırma (Önerilen):**
  1. GitHub deposunda üst menüden **Actions** sekmesine girin.
  2. En son çalışan **Build Mac & Windows Apps** kaydının altındaki **MenuKalori-Windows** dosyasını indirin.
  3. İndirilen ZIP içindeki `MenuKalori.exe` dosyasına çift tıklayarak doğrudan çalıştırın (Python kurulumu gerekmez).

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

Hiçbir kurulum yapmadan kullanmak için `web/index.html` dosyasına çift tıklayıp herhangi bir tarayıcıda açmanız yeterlidir (işletim sisteminize göre Windows 11 veya macOS görünümünü otomatik seçer; **Ayarlar** sekmesinden manuel değiştirilebilir). `menu.txt` veya arayüz güncellendiğinde `python3 web/build_web.py` komutu ile `web/index.html` yeniden üretilebilir.

## Programı Kaldırma / Silme

Uygulama sisteme arka plan servisi veya kayıt defteri girdisi eklemez; aşağıdaki adımlarla bilgisayarınızdan tamamen silebilirsiniz:

- **macOS:**
  1. İndirdiğiniz proje klasörünü (`menu_kalorilendirme`) doğrudan Çöp Sepeti'ne taşıyıp silin.
  2. *(İsteğe bağlı)* Sadece derlenen ikili dosyayı temizlemek için `mac` klasöründe `make clean` çalıştırabilirsiniz.
- **Windows:**
  1. İndirdiğiniz `MenuKalori.exe` dosyasını veya proje klasörünü (`menu_kalorilendirme`) silin.
  2. `.exe` sürümünü kullandıysanız ve düzenlenmiş sözlük verisini de tamamen kaldırmak istiyorsanız `Win + R` tuşlarına basıp `%APPDATA%` yazın, açılan klasördeki `MenuKalori` klasörünü silin.
  3. *(İsteğe bağlı)* Kaynak koddan derlerken kurulan Python paketlerini kaldırmak için Komut İstemi'nde `python -m pip uninstall pywebview pyinstaller` komutunu çalıştırabilirsiniz.
- **Tarayıcı Sürümü (`web/index.html`):**
  - `web/index.html` dosyasını silmeniz yeterlidir. Tarayıcıda saklanan özel sözlük ve tema ayarlarını da silmek isterseniz tarayıcınızın site verilerini temizleyebilirsiniz.
