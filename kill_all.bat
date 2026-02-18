@echo off
echo ============================================
echo  BitRaider2 - Stopping all processes
echo ============================================
echo.

taskkill /IM Client.exe /F >nul 2>&1 && echo Stopped Client.exe || echo Client.exe not running
taskkill /IM StockServer.exe /F >nul 2>&1 && echo Stopped StockServer.exe || echo StockServer.exe not running
taskkill /IM CryptoServer.exe /F >nul 2>&1 && echo Stopped CryptoServer.exe || echo CryptoServer.exe not running
taskkill /IM ChatServer.exe /F >nul 2>&1 && echo Stopped ChatServer.exe || echo ChatServer.exe not running
taskkill /IM SubscriptionServer.exe /F >nul 2>&1 && echo Stopped SubscriptionServer.exe || echo SubscriptionServer.exe not running

echo.
echo Done.
