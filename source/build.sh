#!/bin/bash
# 需要 mingw-w64：apt install g++-mingw-w64
set -e
[ -f data.h ] || python3 gen.py
for a in x86_64:64 i686:32; do p=${a%:*}-w64-mingw32; n=${a#*:}
 $p-windres tip.rc -O coff -o tip$n.o
 $p-g++-win32 -O2 -Wall -Wno-misleading-indentation -fno-exceptions -fno-rtti -shared -static tip.cpp engine.cpp tip$n.o tip.def -o boban$n.dll -Wl,--kill-at,--enable-stdcall-fixup -s -lole32 -loleaut32 -luuid -lgdi32 -luser32 -ladvapi32 -lshell32
done
[ -f setup.cpp ] || exit 0
x86_64-w64-mingw32-windres setup.rc -O coff -o setup.o
x86_64-w64-mingw32-g++-win32 -O2 -Wall -municode -mwindows -static setup.cpp setup.o -o BoBan-Setup.exe -s -lole32 -loleaut32 -luuid -lshell32 -ladvapi32
