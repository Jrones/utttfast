@echo off
cd /d "%~dp0.."
make -s bin/match_old.exe && call run\_run.bat bin\match_old.exe %*


