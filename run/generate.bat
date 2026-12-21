@echo off
cd /d "%~dp0.."
if not exist bin mkdir bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra -Isrc src/training/generate.cpp -o bin/generate.exe -lstdc++exp && call run\_run.bat bin\generate.exe %*
