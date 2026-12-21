@echo off
cd /d "%~dp0.."
if not exist bin mkdir bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra -Isrc src/tools/main.cpp -o bin/play.exe -lstdc++exp && call run\_run.bat bin\play.exe %*
