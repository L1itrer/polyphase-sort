@echo off
if not exist ".\build" mkdir ".\build"
pushd build
del *.* /Q
cl /nologo /Oi /W4 /wd4100 /wd4101 /wd4189 /Z7 ..\src\main.c
popd
