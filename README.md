# Menü Kalori Hesaplayıcı

Yemek menülerindeki (CSV / Excel) kalorileri yerel `menu.txt` veritabanı üzerinden çevrimdışı ve otomatik olarak hesaplayan uygulama.

## Klasör Yapısı

| Klasör / Dosya | Açıklama |
| --- | --- |
| `mac/` | **macOS** uygulaması (C ile yazılmış yerel terminal aracı, `Makefile`, testler ve başlatıcı) |
| `windows/` | **Windows** masaüstü uygulaması (Python + PyWebView arayüzü ve `.exe` derleyici) |
| `web/` | **Mac & Windows** için kurulum gerektirmeyen tek dosyalık çevrimdışı web sürümü (`index.html`) |
| `menu.txt` | Tüm sürümlerin ortak kullandığı yemek ve kalori veritabanı |
| `ornekler/` | Örnek menü CSV / XLSX dosyaları |

## Kurulum

Depoyu bilgisayarınıza indirin (**Code → Download ZIP** ile indirip klasöre çıkarın veya `git clone https://github.com/batublbn/menu_kalorilendirme.git` komutunu çalıştırın), ardından kullandığınız işletim sistemine göre aşağıdaki adımları izleyin:

### macOS (`mac/`)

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
3. CSV dosyanızı Terminal penceresine sürükleyip bırakın ve `Enter` tuşuna basın.
   - Testleri çalıştırmak için `mac` klasöründe `make test` komutunu kullanabilirsiniz.
   - macOS'ta grafik arayüz kullanmak isterseniz `web/index.html` dosyasını tarayıcıda açabilir veya `python3 windows/app.py` çalıştırabilirsiniz.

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

Hiçbir kurulum yapmadan kullanmak için `web/index.html` dosyasına çift tıklayıp herhangi bir tarayıcıda açmanız yeterlidir. `menu.txt` güncellendiğinde `python3 web/build_web.py` komutu ile `web/index.html` yeniden üretilebilir.
