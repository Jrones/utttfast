@echo off
cd /d "%~dp0.."
make -s bin/generate.exe && call run\_run.bat bin\generate.exe %*


