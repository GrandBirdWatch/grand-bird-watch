@echo off
setlocal
"%~dp0runtime\python.exe" -X utf8 -B "%~dp0app\install.py" %*
set "_KF_STATUS=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %_KF_STATUS%
