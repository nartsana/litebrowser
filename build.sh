set -e
cd "$(dirname "$0")"; mkdir -p o
F="-O2 -std=gnu99 -D_WIN32_WINNT=0x0600 -DWINVER=0x0600 -DUNICODE_OFF -march=i686 -DFD_SETSIZE=1100 -Wall -Wno-unused -Ibyedpi -include xpcompat.h"
for f in packets main conev proxy desync mpool extend; do D=; [ $f = main ] && D=-Dmain=ciadpi_main; i686-w64-mingw32-gcc $F $D -c byedpi/$f.c -o o/$f.o; done
i686-w64-mingw32-gcc $F -c xpcompat.c -o o/x.o
i686-w64-mingw32-gcc $F -DUNICODE -D_UNICODE -c launcher.c -o o/l.o
for f in mbedtls/library/*.c; do case $f in *net_sockets.c|*timing.c|*psa*) continue;; esac; i686-w64-mingw32-gcc -O2 -std=gnu99 -D_WIN32_WINNT=0x0501 -march=i686 "-DMBEDTLS_CONFIG_FILE=<mbed_config.h>" -I. -Imbedtls/include -c $f -o o/m_$(basename $f .c).o; done
i686-w64-mingw32-gcc $F "-DMBEDTLS_CONFIG_FILE=<mbed_config.h>" -I. -Imbedtls/include -c doh.c -o o/doh.o
i686-w64-mingw32-gcc $F "-DMBEDTLS_CONFIG_FILE=<mbed_config.h>" -I. -Imbedtls/include -c front.c -o o/front.o
i686-w64-mingw32-gcc $F -DUNICODE -D_UNICODE -c update.c -o o/update.o
R=; [ -f app.rc ] && i686-w64-mingw32-windres app.rc o/r.o && R=o/r.o
i686-w64-mingw32-gcc -municode -mwindows -static -s -o LiteBrowser.exe o/*.o -lws2_32 -lmswsock -lshlwapi -lcomdlg32 -lshell32 -ladvapi32 -Wl,--major-subsystem-version=5,--minor-subsystem-version=1,--major-os-version=5,--minor-os-version=1
