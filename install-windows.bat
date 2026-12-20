@echo off
setlocal
rem Builds Silverback with Visual Studio and installs it for REAPER (and any other VST3 host).
rem Needs: Visual Studio (2022 or newer) with "Desktop development with C++", and Git. Right-click > Run as administrator.

set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSW%" (
  echo Visual Studio was not found. Install Visual Studio Community with the "Desktop development with C++" workload first.
  pause & exit /b 1
)
for /f "usebackq delims=" %%i in (`"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (
  echo Visual Studio is installed but the C++ tools are missing. Re-run the Visual Studio installer and add "Desktop development with C++".
  pause & exit /b 1
)
call "%VSDIR%\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
cd /d "%~dp0"

cmake -S . -B build -A x64 || goto :fail
cmake --build build --config Release --target Silverback_VST3 || goto :fail

set "SRC=%~dp0build\Silverback_artefacts\Release\VST3\Silverback.vst3"
set "DST=%CommonProgramFiles%\VST3\Silverback.vst3"
echo.
echo Installing to "%DST%" ...
xcopy "%SRC%" "%DST%\" /E /I /Y >nul
if errorlevel 1 (
  echo.
  echo Could not copy into "%CommonProgramFiles%\VST3" - run this script as administrator,
  echo or copy the folder "%SRC%" there yourself.
  pause & exit /b 1
)
echo.
echo Done. In REAPER: Options ^> Preferences ^> Plug-ins ^> VST ^> Re-scan, then add "VST3: Silverback".
pause & exit /b 0

:fail
echo.
echo The build failed. Copy the messages above and send them to Claude.
pause & exit /b 1
