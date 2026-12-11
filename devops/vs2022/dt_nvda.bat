@REM Builds dist\dectalk.nvda-addon from the IA32 build (run after dt_buildall.bat and dt_copyfiles.bat).
@REM The 32-bit DECtalk.dll runs in dthost.exe, so the add-on works with 64-bit NVDA (2026.1 and later).
setlocal
set ADDON=dist\nvda
set DRV=%ADDON%\synthDrivers\dectalk
mkdir "%DRV%"

for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set VSDIR=%%i
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" || exit /b 1

cl /nologo /O2 /MT /Fo"%TEMP%\dthost.obj" /Fe"%DRV%\dthost.exe" src\nvda\dthost.c user32.lib || exit /b 1

copy /y src\nvda\manifest.ini "%ADDON%" || exit /b 1
copy /y src\nvda\synthDrivers\dectalk.py "%ADDON%\synthDrivers" || exit /b 1
copy /y dist\IA32\DECtalk.dll "%DRV%" || exit /b 1
copy /y dist\IA32\dtalk_us.dic "%DRV%" || exit /b 1
for /d %%d in ("%VCToolsRedistDir%x86\Microsoft.VC*.CRT") do copy /y "%%d\vcruntime140.dll" "%DRV%" || exit /b 1

powershell -NoProfile -Command "Compress-Archive -Force -Path '%ADDON%\*' -DestinationPath dist\dectalk-nvda.zip" || exit /b 1
move /y dist\dectalk-nvda.zip dist\dectalk.nvda-addon || exit /b 1
rmdir /s /q "%ADDON%"
exit /b 0
