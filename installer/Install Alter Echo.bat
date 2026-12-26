@echo off
rem Starts the installer with the Python that came in the same .zip.
rem Options, for no dialogs: /dir <folder> /iso <disc image> [/noshortcut] [/jobs N]
title Alter Echo installer
if not exist "%~dp0files\python\python.exe" goto notunzipped
"%~dp0files\python\python.exe" -u "%~dp0files\install_windows.py" %*
exit /b %errorlevel%

:notunzipped
echo The rest of the installer is not next to this file.
echo.
echo Unzip the whole download first: right-click AlterEchoInstaller.zip, choose
echo "Extract All", then run "Install Alter Echo" from the new folder.
echo.
pause
exit /b 1
