@echo off
cd /d "%~dp0"
g++ -std=c++17 -O2 -municode -mwindows -static -static-libgcc -static-libstdc++ main.cpp -o ProteusLibStudio.exe -lcomdlg32 -lshell32 -lole32 -ladvapi32 -lcomctl32 -lgdi32 -luser32
