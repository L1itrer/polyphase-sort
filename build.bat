@echo off
if not exist ".\build" mkdir ".\build"
if exist "database.bin" del database.bin
if exist "tape1.bin" del tape1.bin
if exist "tape2.bin" del tape2.bin
if exist "tape3.bin" del tape3.bin
pushd build
del *.* /Q
REM cl /nologo /Oi /W4 /wd4100 /wd4101 /wd4189 /Z7 ..\src\main.c
cl /nologo /Oi /W4 /wd4100 /wd4101 /wd4189 /Z7 ..\src\generate.c
cl /nologo /Oi /W4 /wd4100 /wd4101 /wd4189 /Z7 ..\src\sort.c
cl /nologo /Oi /W4 /wd4100 /wd4101 /wd4189 /Z7 ..\src\input.c
popd
