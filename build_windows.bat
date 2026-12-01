@echo off
rem Builds Pocket Looper as a VST3 on Windows.
rem Needs: Visual Studio 2022 (Desktop development with C++) or Build Tools, plus CMake and Git.
rem The first run downloads JUCE (~100 MB), so it needs internet once.

setlocal
cd /d "%~dp0"

cmake -B build -A x64
if errorlevel 1 goto :fail

cmake --build build --config Release --target PocketLooper_VST3 --parallel
if errorlevel 1 goto :fail

set "OUT=%~dp0build\PocketLooper_artefacts\Release\VST3\Pocket Looper.vst3"
echo.
echo Built: %OUT%
echo.

set "DEST=%CommonProgramFiles%\VST3\Pocket Looper.vst3"
choice /m "Copy it to %CommonProgramFiles%\VST3 now (needs Administrator)"
if errorlevel 2 goto :done

xcopy /E /I /Y "%OUT%" "%DEST%" >nul
if errorlevel 1 (
    echo Copy failed. Right-click this file and "Run as administrator", or copy the folder by hand.
) else (
    echo Installed. In FL Studio: Options ^> Manage plugins ^> Find installed plugins.
)
goto :done

:fail
echo.
echo Build failed. Scroll up for the first error message.

:done
echo.
pause
