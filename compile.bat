@echo off
REM ============================================================================
REM Windows Build Script — Algorithmic Trading Engine v2.0
REM ============================================================================

echo.
echo   ======================================================================
echo        ALGORITHMIC TRADING ENGINE v2.0 — Windows Compiler
echo   ======================================================================
echo.

REM Check for GCC
gcc --version >nul 2>&1
if %errorlevel% neq 0 (
    echo   ERROR: GCC not found!
    echo.
    echo   Install MinGW-w64 and add to PATH.
    pause
    exit /b 1
)

REM Create directories
echo   [1/12] Creating directories...
if not exist obj mkdir obj
if not exist bin mkdir bin
if not exist data mkdir data

set CFLAGS=-Wall -Wextra -O2 -std=c99 -I. -Iinclude
set LDFLAGS=

echo   [2/12] Compiling data_structures.c...
gcc %CFLAGS% -c data_structures.c -o obj\data_structures.o
if %errorlevel% neq 0 goto :error

echo   [3/12] Compiling market_data.c...
gcc %CFLAGS% -c market_data.c -o obj\market_data.o
if %errorlevel% neq 0 goto :error

echo   [4/12] Compiling indicators.c...
gcc %CFLAGS% -c indicators.c -o obj\indicators.o
if %errorlevel% neq 0 goto :error

echo   [5/12] Compiling strategies.c...
gcc %CFLAGS% -c strategies.c -o obj\strategies.o
if %errorlevel% neq 0 goto :error

echo   [6/12] Compiling portfolio_optimizer.c...
gcc %CFLAGS% -c portfolio_optimizer.c -o obj\portfolio_optimizer.o
if %errorlevel% neq 0 goto :error

echo   [7/12] Compiling memory_pool.c...
gcc %CFLAGS% -c src\core\memory_pool.c -o obj\memory_pool.o
if %errorlevel% neq 0 goto :error

echo   [8/12] Compiling engine modules (order, book, matching)...
gcc %CFLAGS% -c src\engine\order.c -o obj\order.o
if %errorlevel% neq 0 goto :error
gcc %CFLAGS% -c src\engine\order_book.c -o obj\order_book.o
if %errorlevel% neq 0 goto :error
gcc %CFLAGS% -c src\engine\matching_engine.c -o obj\matching_engine.o
if %errorlevel% neq 0 goto :error

echo   [9/12] Compiling risk_manager.c...
gcc %CFLAGS% -c src\risk\risk_manager.c -o obj\risk_manager.o
if %errorlevel% neq 0 goto :error

echo   [10/12] Compiling execution and backtest engines...
gcc %CFLAGS% -c src\execution\execution_engine.c -o obj\execution_engine.o
if %errorlevel% neq 0 goto :error
gcc %CFLAGS% -c src\backtest\backtest_engine.c -o obj\backtest_engine.o
if %errorlevel% neq 0 goto :error

echo   [11/12] Compiling utilities and main...
gcc %CFLAGS% -c src\utils\logger.c -o obj\logger.o
if %errorlevel% neq 0 goto :error
gcc %CFLAGS% -c src\utils\timing.c -o obj\timing.o
if %errorlevel% neq 0 goto :error
gcc %CFLAGS% -c src\main.c -o obj\main.o
if %errorlevel% neq 0 goto :error

echo   [12/12] Linking...
gcc obj\data_structures.o obj\market_data.o obj\indicators.o obj\strategies.o obj\portfolio_optimizer.o obj\memory_pool.o obj\order.o obj\order_book.o obj\matching_engine.o obj\risk_manager.o obj\execution_engine.o obj\backtest_engine.o obj\logger.o obj\timing.o obj\main.o -o bin\trading_engine.exe %LDFLAGS%
if %errorlevel% neq 0 goto :error

echo.
echo   ======================================================================
echo                        BUILD SUCCESSFUL!
echo   ======================================================================
echo.
echo   Executable: bin\trading_engine.exe
echo.
echo   To run:     bin\trading_engine.exe
echo.
pause
exit /b 0

:error
echo.
echo   ======================================================================
echo                        BUILD FAILED!
echo   ======================================================================
echo.
echo   Check error messages above.
pause
exit /b 1