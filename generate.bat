@echo off
cd /d "%~dp0"
if not exist bin mkdir bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra src/training/generate.cpp -o bin/generate.exe -lstdc++exp && bin\generate.exe %*