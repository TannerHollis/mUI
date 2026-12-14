@echo off
setlocal
set "OUT=%~dp0..\out\build\x64-debug\apps\sdl_demo"
cd /d "%OUT%" || exit /b 1

if not exist mini-gui.exe (
  echo Missing mini-gui.exe
  exit /b 1
)
if not exist resources\fonts\Ubuntu-Regular.ttf (
  echo Missing resources copy
  exit /b 1
)
if not exist SDL2d.dll if not exist SDL2.dll (
  echo Missing SDL DLL
  exit /b 1
)

del /q output.bmp 2>nul
start "" /b mini-gui.exe
ping -n 4 127.0.0.1 >nul
if not exist output.bmp (
  echo SMOKE_FAIL no output.bmp
  taskkill /im mini-gui.exe /f >nul 2>&1
  exit /b 1
)
echo SMOKE_OK output.bmp created
for %%A in (output.bmp) do echo BMP_SIZE=%%~zA
taskkill /im mini-gui.exe /f >nul 2>&1
echo SMOKE_OK
endlocal
