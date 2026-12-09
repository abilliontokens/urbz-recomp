@echo off
set "GAME_EXE=Urbz"
cd /d "%~dp0"
set "OUT=out\build\release"
if not exist "%OUT%\%GAME_EXE%.exe" call build.bat || exit /b 1
rem the configure step writes where the SDK is
if not exist "%OUT%\sdk_dir.txt" cmake --preset release >nul || exit /b 1
if not exist "%OUT%\sdk_dir.txt" echo %OUT%\sdk_dir.txt was not written, update the SDK. && exit /b 1
set /p SDK=<out\build\release\sdk_dir.txt
rem the release the exe was linked for (CMakeLists.txt writes it once the exe is built): a
rem European build is packaged as -EU; an exe from before that file existed gets it from build.bat
if not exist "%OUT%\urbz_exe_region.txt" call build.bat || exit /b 1
if not exist "%OUT%\urbz_exe_region.txt" echo %OUT%\urbz_exe_region.txt was not written by the build. && exit /b 1
set "PKG=%GAME_EXE%"
set /p REGION=<"%OUT%\urbz_exe_region.txt"
if "%REGION%"=="EU" set "PKG=%GAME_EXE%-EU"
del /q "%PKG%.zip" 2>nul
rem an empty assets folder beside the exe, where the game (files or .iso) goes
rd /s /q "%OUT%\release" 2>nul
mkdir "%OUT%\release\assets"
7z a "%PKG%.zip" ".\%OUT%\%GAME_EXE%.exe" ".\%OUT%\release\assets" .\README.md "%SDK%\THIRD_PARTY.txt"
