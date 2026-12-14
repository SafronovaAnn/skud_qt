# ПО «СКУД-Учёт»

Приложение с графическим интерфейсом на C++17 и Qt5 для учёта сотрудников, выдачи пропусков и контроля проходов через точки доступа (СУБД PostgreSQL, библиотека `libpq`).

## Требования

* **Для запуска в Docker:** Docker Desktop (Windows, Linux, macOS).
* **Для локальной сборки:** Ubuntu 22.04+, компилятор g++ (C++17), CMake 3.16+, Qt5 (`qtbase5-dev`), PostgreSQL 14+ (`libpq-dev`, `postgresql-client`).

---

## Быстрый старт

Скопируйте шаблон переменных окружения:
```bash
cp .env.example .env
```

### 1. Запуск в Docker (Linux, macOS, Windows)

Окно программы открывается в браузере через noVNC.

**Linux / macOS / WSL2:**
```bash
chmod +x docker-run.sh
./docker-run.sh
```

Если возникает ошибка `permission denied while trying to connect to the docker API`, группа `docker` ещё не применилась к текущему сеансу — временно запустите через `sudo`:
```bash
sudo docker compose up -d --build
```

**Windows:**
Запустите Docker Desktop и дважды кликните по файлу `docker-run.bat` (или выполните `docker compose up --build` в терминале).

После сборки откройте в браузере:
```text
http://localhost:6080/vnc.html?autoconnect=true
```
Пароль VNC берётся из `.env` (`VNC_PASSWORD`, по умолчанию `skudpass`).

---

### 2. Локальный запуск без Docker (Ubuntu / Debian)

**Установка зависимостей:**
```bash
sudo apt update
sudo apt install g++ cmake make qtbase5-dev libpq-dev postgresql postgresql-client
```

**Подготовка базы данных:**
```bash
sudo -u postgres psql -c "CREATE USER skud_admin WITH PASSWORD 'skudpass';"
sudo -u postgres psql -c "CREATE DATABASE skud_db OWNER skud_admin;"
psql -h localhost -U skud_admin -d skud_db -f database/init.sql
```

**Сборка и запуск:**
```bash
chmod +x run.sh
./run.sh
```

Ручная сборка из корня проекта:
```bash
cp .env.example .env
mkdir -p build && cd build
cmake ..
make -j$(nproc)
./skud_qt
```

---

## Учётные данные по умолчанию

**Вход в программу:**
* При первом открытии ссылки браузер попросит пароль для доступа к виртуальному экрану. Введите: skudpass
* При первом запуске автоматически создаётся администратор: логин `admin`, пароль `admin`.
* На экране входа доступна кнопка **«Создать нового пользователя»** для регистрации собственной учётной записи (ФИО, отдел, должность, логин и пароль).
* В главном окне на вкладке **«Статистика и обслуживание»** расположена кнопка **«Выйти из системы»** для смены пользователя без перезапуска программы.

**Параметры подключения к БД (задаются в `.env`):**
* `POSTGRES_DB`: `skud_db`
* `POSTGRES_USER`: `skud_admin`
* `POSTGRES_PASSWORD`: `skudpass`
* `DB_HOST`: `db` (в Docker) или `localhost` (локально)
* `DB_PORT`: `5432`

---

## Структура проекта

```text
skud_qt/
├── database/
│   └── init.sql            # Создание 7 таблиц, индексов и справочников
├── exports/                # Выгружаемые отчёты и резервные копии
├── include/                # Заголовочные файлы C++
│   ├── Types.h
│   ├── Security.h
│   ├── Database.h
│   ├── StatsExporter.h
│   ├── BackupManager.h
│   ├── LoginWindow.h
│   └── MainWindow.h
├── src/                    # Исходные файлы реализации
│   ├── main.cpp
│   ├── Security.cpp
│   ├── Database.cpp
│   ├── StatsExporter.cpp
│   ├── BackupManager.cpp
│   ├── LoginWindow.cpp
│   └── MainWindow.cpp
├── CMakeLists.txt          # Сборка проекта через CMake
├── Dockerfile              # Сборка образа Qt5 + noVNC
├── docker-compose.yml      # Запуск контейнеров БД и приложения
├── docker-run.sh           # Скрипт запуска Docker (Linux / macOS)
├── docker-run.bat          # Скрипт запуска Docker (Windows)
├── run.sh                  # Скрипт локальной сборки без Docker
├── .env.example            # Шаблон переменных окружения
├── .dockerignore
├── .gitignore
└── README.md
```

---

## Выгружаемые файлы

При работе с вкладкой «Статистика и обслуживание» программа сохраняет файлы в каталог `exports/` (при локальном запуске из папки сборки — в `build/exports/`):
* `stats.json` — сводная статистика по уровням доступа (`active` / `blocked`) и событиям проходов в формате JSON;
* `backup_skud.sql` — полная резервная копия базы данных, созданная через `pg_dump`.

---

## Решение частых проблем

* **Изменили `database/init.sql`, но таблицы в Docker не обновились**  
  PostgreSQL выполняет `init.sql` только при первом создании тома `pg_data`. Пересоздайте том:
  ```bash
  docker compose down -v
  docker compose up --build
  ```

* **Ошибка `Cannot connect to database` при локальном запуске**  
  Проверьте, что служба PostgreSQL запущена (`sudo systemctl status postgresql`), а в файле `.env` указано `DB_HOST=localhost`.

* **Порт `6080` уже занят другим приложением**  
  В `docker-compose.yml` измените проброс портов на `"6081:6080"` и открывайте `http://localhost:6081/vnc.html?autoconnect=true`.

* **Не открывается окно в браузере (`http://localhost:6080`)**  
  Убедитесь, что контейнеры запущены (`docker compose ps`). Если порт занят — см. пункт выше.  
  Пароль VNC берётся из `.env` (`VNC_PASSWORD`), посмотреть его можно командой `grep VNC_PASSWORD .env`.