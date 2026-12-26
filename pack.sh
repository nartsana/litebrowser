#!/bin/bash
# Собирает LiteBrowser-Setup.exe. Нужны: gcc-mingw-w64-i686-win32, nsis, 7zip.
# Рядом положить: supermium_150_32_setup.exe (github.com/win32ss/supermium, выпуск v150-r350)
# и 7za.exe для 32-битной Windows (npm-пакет 7zip-bin, win/ia32/7za.exe).
set -eu
cd "$(dirname "$0")"
echo "16b16956326ea3f6d7494f2b2a3bb5b50ae686cd39d4029151b9d7208b4b70a7  supermium_150_32_setup.exe" | sha256sum -c
[ ! -e slim ] && [ ! -e p.7z ] || { echo "Сначала уберите старые slim и p.7z"; exit 1; }
bash build.sh
mkdir -p slim/engine
# движок без лишних языков, ярлыков и удалятора
7z x -y -oslim/engine supermium_150_32_setup.exe 'Supermium' \
  '-xr!*.cmd' '-xr!uninstall.exe' '-xr!chrome_proxy.exe' '-xr!chrome_pwa_launcher.exe' '-xr!notification_helper.exe' \
  '-xr!MEIPreload' '-xr!PrivacySandboxAttestationsPreloaded' >/dev/null
find slim/engine/Supermium -path '*/Locales/*' -type f ! -name 'ru*' ! -name 'en-US*' -delete
cp -r app notes LiteBrowser.exe docs/*.txt slim/
(cd slim && 7z a -t7z -mx=9 -md=64m -mfb=273 -mf=BCJ2 ../p.7z . >/dev/null)
makensis -INPUTCHARSET UTF8 -V2 setup.nsi
