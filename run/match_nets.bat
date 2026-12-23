@echo off
cd /d "%~dp0.."
make -s bin/match_nets.exe && call run\_run.bat bin\match_nets.exe %*
