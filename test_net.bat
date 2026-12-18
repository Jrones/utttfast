@echo off
cd /d "%~dp0"
g++ -std=c++23 -O3 -march=native -Wall -Wextra src/test_net.cpp -o bin/test_net.exe -lstdc++exp && bin\test_net.exe