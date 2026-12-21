@echo off
cd /d "%~dp0.."
if not exist bin mkdir bin
g++ -std=c++23 -O3 -march=native -Wall -Wextra -Isrc -shared -static src/python/ut3_c.cpp -o bin/ut3_bot.dll -lstdc++exp && echo built bin\ut3_bot.dll
