@echo off
cd /d "%~dp0"
g++ -std=c++23 -O3 -march=native -Wall -Wextra src/match.cpp -o bin/match.exe -lstdc++exp && bin\match.exe %*