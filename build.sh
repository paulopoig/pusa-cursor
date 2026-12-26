set -e
cd "$(dirname "$0")/src"
x86_64-w64-mingw32-windres app.rc -O coff -o ../app.o
x86_64-w64-mingw32-g++ -std=c++17 -Os -s -municode -mwindows -static -ffunction-sections -fdata-sections -Wl,--gc-sections -fno-rtti -Wall -Wno-unused -Wno-misleading-indentation -Wno-unknown-pragmas main.cpp ../app.o -o "../Pusa Cursor.exe" -lgdiplus -lwinmm -lshell32 -lole32 -ladvapi32 -lgdi32 -luser32
ls -l "../Pusa Cursor.exe"
