@echo off
cd /d "%~dp0.."
if not exist bin mkdir bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra -Isrc src/tools/test_net.cpp -o bin/test_net.exe -lstdc++exp && call run\_run.bat bin\test_net.exe %*
