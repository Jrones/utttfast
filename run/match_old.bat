@echo off
cd /d "%~dp0.."
if not exist bin mkdir bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra -Isrc src/tools/match_old.cpp -o bin/match_old.exe -lstdc++exp && call run\_run.bat bin\match_old.exe %*
