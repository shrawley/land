@echo off
rem Build LAND for MS-DOS with Turbo C 3.0 (small model). Run from this directory.
cd src
tcc -ms -eland.exe land.c gfx_cga.c assets.c > errors.txt
if errorlevel 1 goto failed
copy land.exe .. >nul
del land.exe
del *.obj
cd ..
echo Build OK: LAND.EXE
goto end

:failed
cd ..
echo Build FAILED.

:end
