@echo off
setlocal

:: Path to vcvars64.bat for MSVC 2022 Community
set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"

if not exist "%VCVARS%" (
    echo Error: Could not find vcvars64.bat at %VCVARS%
    exit /b 1
)

:: Setup MSVC environment
call "%VCVARS%"

echo.
echo Building KV Store Server (kvserver.exe)...
cl /nologo /EHsc /std:c++20 /O2 /Iinclude /Fe:kvserver.exe src\Arena.cpp src\SSTable.cpp src\StorageEngine.cpp src\TCPServer.cpp src\WAL.cpp src\server_main.cpp ws2_32.lib

echo.
echo Building Storage Tests (test_storage.exe)...
cl /nologo /EHsc /std:c++20 /O2 /Iinclude /Fe:test_storage.exe src\Arena.cpp src\SSTable.cpp src\StorageEngine.cpp src\TCPServer.cpp src\WAL.cpp tests\test_storage.cpp ws2_32.lib

echo.
echo Build complete!
endlocal
