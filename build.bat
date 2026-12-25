@echo off
rem F16 Flight Model - single exe build (overlay PNG embedded via src\cockpit_png.h)
x86_64-w64-mingw32-gcc -O2 -mwindows -o F16-Flight-Model.exe src\main.c -lm -lwinmm -lole32 -luuid -lgdi32
