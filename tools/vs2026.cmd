@echo off
rem Genera la soluzione per Visual Studio 2026 in build\vs2026 e la apre.
rem Lanciare dalla cartella del progetto, nel "Developer PowerShell" o "Developer Command Prompt"
rem di VS 2026: il suo CMake conosce il generatore "Visual Studio 18 2026" (altrimenti serve CMake 4.2 o successivo).
setlocal
cd /d "%~dp0.."
if "%QTDIR%"=="" (
  echo Imposta prima QTDIR alla cartella di Qt per MSVC, per esempio:
  echo   set QTDIR=C:\Qt\6.8.3\msvc2022_64
  exit /b 1
)
cmake --preset vs2026 || exit /b 1
for %%f in (build\vs2026\*.slnx build\vs2026\*.sln) do (
  start "" "%%f"
  goto :fine
)
echo Soluzione non trovata in build\vs2026
:fine
endlocal
