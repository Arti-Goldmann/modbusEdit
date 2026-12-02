@echo off
echo Copying modbusEdit.exe to Release folder...

REM %1 = full path to the freshly built modbusEdit.exe (passed from CMake)
REM %2 = Qt bin directory containing windeployqt.exe (passed from CMake)
REM %3 = full path to the console modbusEdit-cli.exe (passed from CMake)
set "EXE_PATH=%~1"
set "QT_BIN_DIR=%~2"
set "CLI_PATH=%~3"

REM Fallback to the 6.10.2 build path if no argument was provided
if "%EXE_PATH%"=="" set "EXE_PATH=build\Desktop_Qt_6_10_2_MinGW_64_bit-Debug\modbusEdit.exe"
if "%QT_BIN_DIR%"=="" set "QT_BIN_DIR=C:\Qt\6.10.2\mingw_64\bin"
if "%CLI_PATH%"=="" set "CLI_PATH=build\Desktop_Qt_6_10_2_MinGW_64_bit-Debug\modbusEdit-cli.exe"

REM CMake passes forward-slash paths; cmd copy/windeployqt need backslashes
set "EXE_PATH=%EXE_PATH:/=\%"
set "QT_BIN_DIR=%QT_BIN_DIR:/=\%"
set "CLI_PATH=%CLI_PATH:/=\%"

if not exist "%EXE_PATH%" (
    echo Error: built exe not found at "%EXE_PATH%"
    exit /b 1
)

REM Create Release directory if it doesn't exist
if not exist "Release" mkdir Release

REM Copy the executable
copy /Y "%EXE_PATH%" "Release\modbusEdit.exe"

if %errorlevel% neq 0 (
    echo Error copying file!
    exit /b 1
)

echo File copied successfully!

REM Console twin for scripts/agents (uses the same Qt DLLs as modbusEdit.exe)
if exist "%CLI_PATH%" (
    copy /Y "%CLI_PATH%" "Release\modbusEdit-cli.exe"
    if errorlevel 1 (
        echo Error copying modbusEdit-cli.exe!
        exit /b 1
    )
)

REM Always run windeployqt so DLLs stay in sync with the active Qt kit.
REM windeployqt is incremental (it only updates changed files), so this is
REM cheap and stays correct when switching between Qt versions.
echo Running windeployqt...
cd Release
"%QT_BIN_DIR%\windeployqt.exe" --no-translations modbusEdit.exe
if errorlevel 1 (
    echo Error running windeployqt!
    cd ..
    exit /b 1
)
cd ..

echo Deployment completed successfully!
