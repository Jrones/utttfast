@echo off
cd /d "%~dp0.."
make -s bin/play.exe && call run\_run.bat bin\play.exe %*

