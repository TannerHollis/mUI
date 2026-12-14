@echo off
setlocal
call "%~dp0configure_and_build.bat" build-only || exit /b 1
cd /d "%~dp0..\out\build\x64-debug\apps\sdl_demo" || exit /b 1
del /q output.bmp 2>nul
start "" /b mini-gui.exe
ping -n 4 127.0.0.1 >nul
if exist output.bmp (
  echo SMOKE_OK
  for %%A in (output.bmp) do echo BMP_SIZE=%%~zA
) else (
  echo SMOKE_FAIL
  taskkill /im mini-gui.exe /f >nul 2>&1
  exit /b 1
)
taskkill /im mini-gui.exe /f >nul 2>&1
endlocal
