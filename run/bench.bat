@echo off

cd /d "%~dp0.."
make -s bin/bench.exe && call run\_run.bat bin\bench.exe %*

