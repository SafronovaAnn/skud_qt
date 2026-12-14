#!/bin/bash
# Скрипт для запуска ПО «СКУД-Учёт» в Docker

export LANG=C.UTF-8
echo "Запуск ПО «СКУД-Учёт» в Docker..."

# Если файл .env ещё не создан, копирование из шаблона
if [ ! -f .env ] && [ -f .env.example ]; then
    cp .env.example .env
fi

# Актуальный пароль VNC из .env
VNC_PASS=$(grep -E '^VNC_PASSWORD=' .env 2>/dev/null | tail -1 | cut -d'=' -f2-)

# Установленная версия Docker Compose
if command -v docker &> /dev/null && docker compose version &> /dev/null; then
    COMPOSE_CMD="docker compose"
elif command -v docker-compose &> /dev/null; then
    COMPOSE_CMD="docker-compose"
else
    echo "Ошибка: Docker Compose не найден. Установите Docker."
    exit 1
fi

echo После сборки откройте в браузере:
echo   http://localhost:6080/vnc.html?autoconnect=true
echo Пароль: %VNC_PASS%
echo Вход в программу: admin / admin
echo Для остановки нажмите Ctrl+C

$COMPOSE_CMD up --build