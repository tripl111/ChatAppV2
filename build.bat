@echo off
REM Build script for Chat Application
REM Uses Visual Studio compiler (cl.exe)
REM Run from Developer Command Prompt or Developer PowerShell

echo ========================================
echo    Building Chat Application
echo ========================================
echo.

REM Create output directory
if not exist "bin" mkdir bin

REM Compile Server (Console Application)
echo [1/2] Building Server...
cl /nologo /W3 /Fe:bin\ChatServer.exe server\server.c /I common ^
   /link Ws2_32.lib

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Server build failed!
    exit /b 1
)
echo       Server built successfully: bin\ChatServer.exe
echo.

REM Compile Client (Windows GUI Application)
echo [2/2] Building Client...
cl /nologo /W3 /Fe:bin\ChatClient.exe client\client.c /I common ^
   /link Ws2_32.lib Comctl32.lib User32.lib Gdi32.lib /SUBSYSTEM:WINDOWS

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Client build failed!
    exit /b 1
)
echo       Client built successfully: bin\ChatClient.exe
echo.

REM Cleanup object files
del *.obj 2>nul

echo ========================================
echo    Build Complete!
echo ========================================
echo.
echo To run:
echo   1. Start server:  bin\ChatServer.exe
echo   2. Start client:  bin\ChatClient.exe
echo.
echo The server listens on port 9090.
echo Multiple clients can connect simultaneously.
echo.
