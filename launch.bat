@echo off
echo ============================================
echo  BitRaider2 - Launching all servers + client
echo ============================================
echo.

set BINDIR=%~dp0bin\Debug

if not exist "%BINDIR%\SubscriptionServer.exe" (
    echo ERROR: Build the solution first. No binaries found in %BINDIR%
    pause
    exit /b 1
)

echo [1/7] Starting SubscriptionServer (TCP :8001, multicast recv 239.1.1.1:8001)...
pushd "%~dp0SubscriptionServer"
start "SubscriptionServer" "%BINDIR%\SubscriptionServer.exe"
popd
timeout /t 1 /nobreak >nul

echo [2/7] Starting ChatServer (TCP :8002)...
pushd "%~dp0ChatServer"
start "ChatServer" "%BINDIR%\ChatServer.exe"
popd
timeout /t 1 /nobreak >nul

echo [3/7] Starting StockServer (UDP multicast 239.1.1.1:8001)...
pushd "%~dp0StockServer"
start "StockServer" "%BINDIR%\StockServer.exe"
popd
timeout /t 1 /nobreak >nul

echo [4/7] Starting CryptoServer (UDP multicast 239.1.1.1:8001)...
pushd "%~dp0CryptoServer"
start "CryptoServer" "%BINDIR%\CryptoServer.exe"
popd
timeout /t 1 /nobreak >nul

echo [5/7] Starting Client 1 (stocks: NVDA,GOOGL,AMZN,MSFT,TSLA,MSTR)...
pushd "%~dp0Client"
start "Client 1 - Stocks" "%BINDIR%\Client.exe" --stocks NVDA,GOOGL,AMZN,MSFT,TSLA,MSTR
popd
timeout /t 1 /nobreak >nul

echo [6/7] Starting Client 2 (crypto: BTC,SOL,ETH)...
pushd "%~dp0Client"
start "Client 2 - Crypto" "%BINDIR%\Client.exe" --crypto BTC,SOL,ETH
popd
timeout /t 1 /nobreak >nul

echo [7/7] Starting Client 3 (stocks + crypto filtered)...
pushd "%~dp0Client"
start "Client 3 - Mixed" "%BINDIR%\Client.exe" --stocks NVDA,GOOGL,AMZN,MSFT,TSLA,MSTR --crypto BTC,SOL,ETH
popd

echo.
echo All processes launched. Use kill_all.bat to stop them.
