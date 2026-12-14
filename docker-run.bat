@echo off
chcp 65001 > nul
echo Запуск ПО «СКУД-Учёт» в Docker...

if not exist .env (
    if exist .env.example copy .env.example .env > nul
)

set VNC_PASS=skud123
if exist .env (
    for /f "usebackq tokens=1,* delims==" %%A in (".env") do (
        if "%%A"=="VNC_PASSWORD" set VNC_PASS=%%B
    )
)

where docker > nul 2>&1
if errorlevel 1 (
    echo Ошибка: Docker не найден. Установите Docker Desktop.
    pause
    exit /b 1
)

docker compose version > nul 2>&1
if errorlevel 1 (
    echo Ошибка: Docker Compose не найден.
    pause
    exit /b 1
)

echo После сборки откройте в браузере:
echo   http://localhost:6080/vnc.html?autoconnect=true
echo Пароль: %VNC_PASS%
echo Вход в программу: admin / admin
echo Для остановки нажмите Ctrl+C

docker compose up --build
pause