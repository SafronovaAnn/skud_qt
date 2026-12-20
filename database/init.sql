-- Таблица отделов
CREATE TABLE IF NOT EXISTS departments (
    dept_num SERIAL PRIMARY KEY,
    name VARCHAR(50) UNIQUE NOT NULL
);

-- Таблица сотрудников
CREATE TABLE IF NOT EXISTS employees (
    emp_code SERIAL PRIMARY KEY,
    full_name VARCHAR(100) NOT NULL,
    dept_num INT NOT NULL REFERENCES departments(dept_num),
    position VARCHAR(50) NOT NULL,
    hire_date DATE NOT NULL,
    is_deleted BOOLEAN NOT NULL DEFAULT FALSE
);

-- Таблица учетных данных
CREATE TABLE IF NOT EXISTS auth_credentials (
    auth_code SERIAL PRIMARY KEY,
    emp_code INT UNIQUE NOT NULL REFERENCES employees(emp_code),
    login VARCHAR(32) UNIQUE NOT NULL,
    salt VARCHAR(32) NOT NULL,
    password_hash VARCHAR(128) NOT NULL,
    role VARCHAR(20) NOT NULL DEFAULT 'admin' CHECK (role IN ('admin', 'operator'))
);

-- Справочник уровней доступа
CREATE TABLE IF NOT EXISTS access_levels (
    level_code INT PRIMARY KEY CHECK (level_code BETWEEN 1 AND 5),
    name VARCHAR(40) NOT NULL,
    description VARCHAR(120) NOT NULL
);

-- Таблица пропусков
CREATE TABLE IF NOT EXISTS passes (
    pass_code VARCHAR(16) PRIMARY KEY,
    emp_code INT NOT NULL REFERENCES employees(emp_code),
    owner_login VARCHAR(32) NOT NULL DEFAULT 'admin',
    pass_type VARCHAR(20) NOT NULL DEFAULT 'RFID' CHECK (pass_type IN ('RFID', 'MAGNETIC', 'BIOMETRIC')),
    level_code INT NOT NULL REFERENCES access_levels(level_code),
    issue_date DATE NOT NULL,
    expiry_date DATE NOT NULL,
    status SMALLINT NOT NULL DEFAULT 1 CHECK (status IN (0, 1)),
    checksum BIGINT NOT NULL,
    photo_path VARCHAR(255) NOT NULL DEFAULT ''
);

-- Справочник точек доступа
CREATE TABLE IF NOT EXISTS access_points (
    point_code VARCHAR(16) PRIMARY KEY,
    name VARCHAR(60) NOT NULL,
    zone VARCHAR(60) NOT NULL,
    required_level INT NOT NULL REFERENCES access_levels(level_code),
    open_time TIME NOT NULL DEFAULT '00:00:00',
    close_time TIME NOT NULL DEFAULT '23:59:59',
    normal_level INT NOT NULL DEFAULT 1 CHECK (normal_level BETWEEN 1 AND 5)
);

-- Журнал проходов
CREATE TABLE IF NOT EXISTS pass_journal (
    event_code SERIAL PRIMARY KEY,
    event_time TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    pass_code VARCHAR(16) NOT NULL REFERENCES passes(pass_code),
    point_code VARCHAR(16) NOT NULL REFERENCES access_points(point_code),
    direction VARCHAR(10) NOT NULL CHECK (direction IN ('IN', 'OUT')),
    event_code_str VARCHAR(30) NOT NULL CHECK (event_code_str IN (
        'GRANTED',
        'DENIED_BLOCKED',
        'DENIED_EXPIRED',
        'DENIED_LEVEL',
        'DENIED_TIME',
        'ALERT_CRC',
        'DENIED_ANTIPASSBACK_IN',
        'DENIED_ANTIPASSBACK_OUT'
    ))
);

-- Индексы
CREATE INDEX IF NOT EXISTS idx_journal_datetime ON pass_journal(event_time);
CREATE INDEX IF NOT EXISTS idx_journal_pass ON pass_journal(pass_code);
CREATE INDEX IF NOT EXISTS idx_journal_point ON pass_journal(point_code);

-- Уровни доступа
INSERT INTO access_levels (level_code, name, description) VALUES
    (1, 'Гостевой', 'Центральная проходная и холл первого этажа'),
    (2, 'Базовый', 'Общие офисные и производственные помещения'),
    (3, 'Служебный', 'Финансовый отдел, кадры и архив документов'),
    (4, 'Режимный', 'Серверные помещения и кроссовые узлы связи'),
    (5, 'Полный', 'Круглосуточный доступ ко всем зонам объекта')
ON CONFLICT (level_code) DO NOTHING;

-- Точки доступа
INSERT INTO access_points (point_code, name, zone, required_level, open_time, close_time) VALUES
    ('TD-1', 'Турникет №1 (Главный вход)', 'Центральная проходная', 1, '06:00:00', '23:00:00'),
    ('TD-2', 'Считыватель 204 (Бухгалтерия)', 'Административный корпус', 3, '08:00:00', '20:00:00'),
    ('TD-3', 'Шлюз №1 (Серверная)', 'Серверная и узел связи', 4, '00:00:00', '23:59:59')
ON CONFLICT (point_code) DO NOTHING;