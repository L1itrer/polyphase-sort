@echo off
if not exist ".\build" mkdir ".\build"
pushd build
cl /nologo /Oi /W4 /wd4100 /wd4101 /Z7 ..\src\main.c
popd
