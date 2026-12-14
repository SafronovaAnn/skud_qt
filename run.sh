#!/bin/bash
# Скрипт для локальной сборки и запуска
export LANG=C.UTF-8
echo "Локальная сборка ПО «СКУД-Учёт»..."

# Переменные из .env
if [ -f .env ]; then
    export $(grep -v '^#' .env | grep -v '^\s*$' | xargs)
elif [ -f .env.example ]; then
    echo "Файл .env не найден. Копируем из .env.example..."
    cp .env.example .env
    export $(grep -v '^#' .env | grep -v '^\s*$' | xargs)
fi

# Для локального запуска БД на localhost
export DB_HOST="${DB_HOST_LOCAL:-localhost}"

echo "DB_HOST: $DB_HOST:$DB_PORT"
echo "DB_NAME: $POSTGRES_DB"
echo "DB_USER: $POSTGRES_USER"

mkdir -p build
cd build || exit 1

cmake .. || { echo "Ошибка CMake"; exit 1; }
cmake --build . || { echo "Ошибка сборки"; exit 1; }

echo "Запуск приложения"
./skud_qt