@echo off
rem Generates rt\py\micropython_embed from the MicroPython submodule. It needs
rem GNU make, Python 3, and a GCC on the PATH, and it runs through a POSIX shell
rem such as Git Bash: bash generate.sh
bash "%~dp0generate.sh" %*
