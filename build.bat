@echo off
cd /d "%~dp0"
if not exist bin mkdir bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra src/main.cpp -o bin/uttt.exe -lstdc++exp && call run.bat %*