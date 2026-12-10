@echo off
cd /d "%~dp0"
where cl >nul 2>&1
if errorlevel 1 (
  echo Open "x64 Native Tools Command Prompt for VS 2022" and run this file again.
  echo Install MSVC C++ Desktop Development workload if needed.
  pause
  exit /b 1
)
cl /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /DUNICODE /D_UNICODE main.cpp /Fe:ProteusLibStudio.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comdlg32.lib shell32.lib ole32.lib advapi32.lib comctl32.lib
if errorlevel 1 exit /b 1
echo Build complete: ProteusLibStudio.exe
