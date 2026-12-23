@echo off
cd /d "%~dp0.."
make -s bin/test_net.exe && call run\_run.bat bin\test_net.exe %*
