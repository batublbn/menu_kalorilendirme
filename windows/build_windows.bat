@echo off
chcp 65001 >nul
echo ============================================
echo   Menu Kalori - Windows .exe Derleyici
echo ============================================
echo.

cd /d "%~dp0"

if not exist "data" mkdir data
copy /Y "..\menu.txt" "data\menu.txt" >nul

echo [1/3] Gerekli Python paketleri kuruluyor (pywebview, pyinstaller)...
python -m pip install --upgrade pip
python -m pip install -r requirements-windows.txt
if errorlevel 1 (
    echo Hata: Paket kurulumu basarisiz oldu. Python 3.9+ kurulu oldugundan emin olun.
    pause
    exit /b 1
)

echo [2/3] Tek dosyalik MenuKalori.exe olusturuluyor...
python -m PyInstaller ^
    --noconfirm ^
    --clean ^
    --onefile ^
    --windowed ^
    --name "MenuKalori" ^
    --icon "assets\icon.ico" ^
    --add-data "ui;ui" ^
    --add-data "data\menu.txt;data" ^
    app.py

if errorlevel 1 (
    echo Hata: Derleme basarisiz oldu!
    pause
    exit /b 1
)

echo [3/3] Tamamlandi!
echo Cikti dosyasi: %~dp0dist\MenuKalori.exe
echo.
pause
