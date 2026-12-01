@echo off
cd /d "%~dp0"
x86_64-w64-mingw32-gcc -std=c11 -O2 -Wall -Wextra -Werror -municode -mwindows -static -s Vortex_BIOS_Editor_v2.2.0.c -o Vortex_BIOS_Editor_v2.2.0_Prototype.exe -lcomctl32 -lcomdlg32 -lgdi32 -ldwmapi -lwbemuuid -lole32 -loleaut32 -luuid -lversion
if errorlevel 1 exit /b 1
echo Build complete.
