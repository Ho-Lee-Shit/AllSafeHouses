@echo off
setlocal
where cl >nul 2>nul
if errorlevel 1 (
    echo Run this from a Visual Studio Developer Command Prompt.
    exit /b 1
)
pushd "%~dp0"
cl /nologo /LD /std:c++17 /EHsc /O2 /I "vicehook\inc" "AllSafeHouses.cpp" "vicehook\lib\ViceHook.lib" user32.lib /Fe:"..\AllSafeHouses.asi"
set ERR=%ERRORLEVEL%
popd
exit /b %ERR%
