@echo off
setlocal
cd /d "%~dp0"
python -m PyInstaller --noconfirm --clean --onefile --windowed --name AllSafeHousesSaveFixer --distpath "..\dist" --workpath "build-pyinstaller" --specpath "." --add-binary "jh-savepack.exe;." "fix_save.py"
if errorlevel 1 exit /b 1
echo Built ..\dist\AllSafeHousesSaveFixer.exe
