#include "Database.h"
#include "Security.h"
#include <cctype>

using namespace std;

// Дополнительные функции для перевода строк
static string toUpperAscii(const string& input) {
    string out = input;
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(toupper(static_cast<unsigned char>(out[i])));
    }
    return out;
}

static string passTypeToDb(const string& uiType) {
    if (uiType == "Магнитный бейдж") return "MAGNETIC";
    if (uiType == "Биометрия") return "BIOMETRIC";
    return "RFID";
}

static string passTypeFromDb(const string& dbType) {
    if (dbType == "MAGNETIC") return "Магнитный бейдж";
    if (dbType == "BIOMETRIC") return "Биометрия";
    return "RFID-карта";
}

static string directionToDb(const string& uiDir) {
    if (uiDir == "Выход") return "OUT";
    return "IN";
}

static string directionFromDb(const string& dbDir) {
    if (dbDir == "OUT") return "Выход";
    return "Вход";
}

static string eventTextFromDb(const string& dbCode) {
    if (dbCode == "GRANTED") return "Проход разрешён";
    if (dbCode == "DENIED_BLOCKED") return "Отказ: пропуск заблокирован";
    if (dbCode == "DENIED_EXPIRED") return "Отказ: срок действия пропуска неактивен";
    if (dbCode == "DENIED_LEVEL") return "Отказ: недостаточный уровень доступа";
    if (dbCode == "DENIED_TIME") return "Отказ: вне времени работы точки доступа";
    if (dbCode == "DENIED_ANTIPASSBACK_IN") return "Отказ: повторный вход (сотрудник уже на объекте)";
    if (dbCode == "DENIED_ANTIPASSBACK_OUT") return "Отказ: повторный выход (сотрудник вне объекта)";
    if (dbCode == "ALERT_CRC") return "Предупреждение: нарушена целостность карты";
    return dbCode;
}

Database::Database(const string& connInfo) {
    conn = PQconnectdb(connInfo.c_str());
    if (PQstatus(conn) != CONNECTION_OK) {
        lastError = PQerrorMessage(conn);
        PQfinish(conn);
        conn = nullptr;
    } else {
        PGresult* resMig = PQexec(conn, "ALTER TABLE passes ADD COLUMN IF NOT EXISTS owner_login VARCHAR(32) NOT NULL DEFAULT 'admin';");
        if (resMig) PQclear(resMig);
        PGresult* resMig2 = PQexec(conn, "ALTER TABLE auth_credentials ADD COLUMN IF NOT EXISTS role VARCHAR(20) NOT NULL DEFAULT 'admin';");
        if (resMig2) PQclear(resMig2);
        PGresult* resMig3 = PQexec(conn, "ALTER TABLE access_points ADD COLUMN IF NOT EXISTS normal_level INT NOT NULL DEFAULT 1;");
        if (resMig3) PQclear(resMig3);
        PGresult* resMig4 = PQexec(conn, "UPDATE access_points SET normal_level = required_level WHERE normal_level = 1 AND required_level > 1;");
        if (resMig4) PQclear(resMig4);
        PGresult* resMig5 = PQexec(conn, "ALTER TABLE passes ADD COLUMN IF NOT EXISTS photo_path VARCHAR(255) NOT NULL DEFAULT '';");
        if (resMig5) PQclear(resMig5);

    }
}

Database::~Database() {
    if (conn != nullptr) {
        PQfinish(conn);
    }
}

bool Database::isConnected() const {
    return conn != nullptr && PQstatus(conn) == CONNECTION_OK;
}

string Database::getLastError() const {
    return lastError;
}

PGconn* Database::getConnection() const {
    return conn;
}

void Database::setCurrentUser(const string& login) {
    currentUser = login;
}

int Database::getOrCreateDepartment(const string& deptName) {
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return -1;
    }
    const char* params[1] = { deptName.c_str() };
    PGresult* insRes = PQexecParams(conn,
        "INSERT INTO departments(name) VALUES($1) ON CONFLICT(name) DO NOTHING;",
        1, 0, params, 0, 0, 0);
    if (insRes == nullptr || PQresultStatus(insRes) != PGRES_COMMAND_OK) {
        lastError = PQerrorMessage(conn);
        if (insRes != nullptr) PQclear(insRes);
        return -1;
    }
    PQclear(insRes);

    PGresult* selRes = PQexecParams(conn,
        "SELECT dept_num FROM departments WHERE name = $1;",
        1, 0, params, 0, 0, 0);
    if (selRes == nullptr || PQresultStatus(selRes) != PGRES_TUPLES_OK || PQntuples(selRes) == 0) {
        lastError = PQerrorMessage(conn);
        if (selRes != nullptr) PQclear(selRes);
        return -1;
    }
    int deptNum = stoi(PQgetvalue(selRes, 0, 0));
    PQclear(selRes);
    return deptNum;
}

bool Database::hasAnyAdmin() {
    if (!isConnected()) {
        return false;
    }
    PGresult* res = PQexec(conn, "SELECT COUNT(*) FROM auth_credentials;");
    if (res == nullptr || PQresultStatus(res) != PGRES_TUPLES_OK) {
        lastError = PQerrorMessage(conn);
        if (res != nullptr) PQclear(res);
        return false;
    }
    int count = stoi(PQgetvalue(res, 0, 0));
    PQclear(res);
    return count > 0;
}

void Database::ensureDefaultAdmin() {
    if (!isConnected()) {
        return;
    }
    if (!hasAnyAdmin()) {
        registerAdmin("Системный администратор", "Отдел ИБ", "Администратор СКУД", "admin", "admin", "admin");
    }
}

bool Database::registerAdmin(const string& fullName, const string& department,
                             const string& position, const string& login, const string& password, const string& role) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }

    int deptNum = getOrCreateDepartment(department);
    if (deptNum < 0) return false;

    string today = Security::currentDateISO();
    string deptStr = to_string(deptNum);
    string safeRole = (role == "operator") ? "operator" : "admin";

    PQclear(PQexec(conn, "BEGIN;"));

    const char* empParams[4] = { fullName.c_str(), deptStr.c_str(), position.c_str(), today.c_str() };
    PGresult* empRes = PQexecParams(conn,
        "INSERT INTO employees(full_name, dept_num, position, hire_date, is_deleted) "
        "VALUES($1, $2::int, $3, $4::date, FALSE) RETURNING emp_code;",
        4, 0, empParams, 0, 0, 0);

    if (empRes == nullptr || PQresultStatus(empRes) != PGRES_TUPLES_OK) {
        lastError = PQerrorMessage(conn);
        if (empRes != nullptr) PQclear(empRes);
        PQclear(PQexec(conn, "ROLLBACK;"));
        return false;
    }
    string empCode = PQgetvalue(empRes, 0, 0);
    PQclear(empRes);

    string salt = Security::generateSaltHex();
    string hash = Security::hashPasswordHex(salt, password);

     const char* authParams[5] = { empCode.c_str(), login.c_str(), salt.c_str(), hash.c_str(), safeRole.c_str() };
    PGresult* authRes = PQexecParams(conn,
        "INSERT INTO auth_credentials(emp_code, login, salt, password_hash, role) "
        "VALUES($1::int, $2, $3, $4, $5);",
        5, 0, authParams, 0, 0, 0);

    if (authRes == nullptr || PQresultStatus(authRes) != PGRES_COMMAND_OK) {
        lastError = string("Ошибка записи учётных данных: ") + PQerrorMessage(conn);
        if (authRes != nullptr) PQclear(authRes);
        PQclear(PQexec(conn, "ROLLBACK;"));
        return false;
    }
    PQclear(authRes);
    PQclear(PQexec(conn, "COMMIT;"));
    return true;
}

string Database::getUserRole(const string& login) {
    if (!isConnected()) return "admin";
    const char* params[1] = { login.c_str() };
    PGresult* res = PQexecParams(conn,
        "SELECT role FROM auth_credentials WHERE login = $1;",
        1, 0, params, 0, 0, 0);
    if (res == nullptr || PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0) {
        if (res != nullptr) PQclear(res);
        return "admin";
    }
    string role = PQgetvalue(res, 0, 0);
    PQclear(res);
    return role;
}

bool Database::checkLogin(const string& login, const string& password) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }

    const char* params[1] = { login.c_str() };
    PGresult* res = PQexecParams(conn,
        "SELECT salt, password_hash FROM auth_credentials WHERE login = $1;",
        1, 0, params, 0, 0, 0);

    if (res == nullptr || PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0) {
        lastError = "Неверный логин или пароль.";
        if (res != nullptr) PQclear(res);
        return false;
    }
    string salt = PQgetvalue(res, 0, 0);
    string storedHash = PQgetvalue(res, 0, 1);
    PQclear(res);

    if (Security::hashPasswordHex(salt, password) != storedHash) {
        lastError = "Неверный логин или пароль.";
        return false;
    }
    return true;
}

vector<EmployeeCard> Database::getAllCards(const string& searchFilter) {
    vector<EmployeeCard> list;
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return list;
    }

    string sql =
        "SELECT p.pass_code, e.full_name, d.name, e.position, e.hire_date, "
        "p.pass_type, p.level_code, a.description, p.issue_date, p.expiry_date, "
        "p.status, p.checksum, p.photo_path "
        "FROM passes p "
        "JOIN employees e ON p.emp_code = e.emp_code "
        "JOIN departments d ON e.dept_num = d.dept_num "
        "JOIN access_levels a ON p.level_code = a.level_code "
        "WHERE e.is_deleted = FALSE AND p.owner_login = $1 "; //Фильтр по логину

    PGresult* res = nullptr;
    if (!searchFilter.empty()) {
        // Поиск по номеру пропуска
        sql += "AND LOWER(p.pass_code) LIKE LOWER($2) ";
        sql += "ORDER BY p.pass_code;";
        
        string pattern = "%" + searchFilter + "%";
        const char* params[2] = { currentUser.c_str(), pattern.c_str() };
        res = PQexecParams(conn, sql.c_str(), 2, 0, params, 0, 0, 0);
    } else {
        sql += "ORDER BY p.pass_code;";
        const char* params[1] = { currentUser.c_str() };
        res = PQexecParams(conn, sql.c_str(), 1, 0, params, 0, 0, 0);
    }

    if (res == nullptr || PQresultStatus(res) != PGRES_TUPLES_OK) {
        lastError = PQerrorMessage(conn);
        if (res != nullptr) PQclear(res);
        return list;
    }

    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        EmployeeCard c;
        c.cardNumber = PQgetvalue(res, i, 0);
        c.fullName = PQgetvalue(res, i, 1);
        c.department = PQgetvalue(res, i, 2);
        c.position = PQgetvalue(res, i, 3);
        c.hireDate = PQgetvalue(res, i, 4);
        c.cardType = passTypeFromDb(PQgetvalue(res, i, 5));
        c.accessLevel = stoi(PQgetvalue(res, i, 6));
        c.zoneDescription = PQgetvalue(res, i, 7);
        c.issueDate = PQgetvalue(res, i, 8);
        c.expiryDate = PQgetvalue(res, i, 9);
        c.status = stoi(PQgetvalue(res, i, 10));
        c.checksum = static_cast<uint32_t>(stoul(PQgetvalue(res, i, 11)));
        c.photoPath = PQgetvalue(res, i, 12);
        list.push_back(c);
    }
    PQclear(res);
    return list;
}

EmployeeCard Database::getCardByNumber(const string& cardNumber) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return EmployeeCard{};
    }

    string upperCode = toUpperAscii(cardNumber);
    const char* params[1] = { upperCode.c_str() };
    PGresult* res = PQexecParams(conn,
        "SELECT p.pass_code, e.full_name, d.name, e.position, e.hire_date, "
        "p.pass_type, p.level_code, a.description, p.issue_date, p.expiry_date, "
        "p.status, p.checksum, p.photo_path "
        "FROM passes p "
        "JOIN employees e ON p.emp_code = e.emp_code "
        "JOIN departments d ON e.dept_num = d.dept_num "
        "JOIN access_levels a ON p.level_code = a.level_code "
        "WHERE p.pass_code = $1 AND e.is_deleted = FALSE;",
        1, 0, params, 0, 0, 0);

    if (res == nullptr || PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0) {
        if (res != nullptr) PQclear(res);
        return EmployeeCard{};
    }

    EmployeeCard c;
    c.cardNumber = PQgetvalue(res, 0, 0);
    c.fullName = PQgetvalue(res, 0, 1);
    c.department = PQgetvalue(res, 0, 2);
    c.position = PQgetvalue(res, 0, 3);
    c.hireDate = PQgetvalue(res, 0, 4);
    c.cardType = passTypeFromDb(PQgetvalue(res, 0, 5));
    c.accessLevel = stoi(PQgetvalue(res, 0, 6));
    c.zoneDescription = PQgetvalue(res, 0, 7);
    c.issueDate = PQgetvalue(res, 0, 8);
    c.expiryDate = PQgetvalue(res, 0, 9);
    c.status = stoi(PQgetvalue(res, 0, 10));
    c.checksum = static_cast<uint32_t>(stoul(PQgetvalue(res, 0, 11)));
    c.photoPath = PQgetvalue(res, 0, 12);
    PQclear(res);
    return c;
}

bool Database::addEmployeeWithCard(const EmployeeCard& inputCard) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }

    EmployeeCard card = inputCard;
    card.cardNumber = toUpperAscii(card.cardNumber);

    int deptNum = getOrCreateDepartment(card.department);
    if (deptNum < 0) return false;

    PQclear(PQexec(conn, "BEGIN;"));

    // Добавление сотрудника
    string deptStr = to_string(deptNum);
    const char* empParams[4] = {
        card.fullName.c_str(), deptStr.c_str(), card.position.c_str(), card.hireDate.c_str()
    };
    PGresult* empRes = PQexecParams(conn,
        "INSERT INTO employees(full_name, dept_num, position, hire_date, is_deleted) "
        "VALUES($1, $2::int, $3, $4::date, FALSE) RETURNING emp_code;",
        4, 0, empParams, 0, 0, 0);

    if (empRes == nullptr || PQresultStatus(empRes) != PGRES_TUPLES_OK) {
        lastError = PQerrorMessage(conn);
        if (empRes != nullptr) PQclear(empRes);
        PQclear(PQexec(conn, "ROLLBACK;"));
        return false;
    }
    string empCode = PQgetvalue(empRes, 0, 0);
    PQclear(empRes);

    // Расчет CRC32
    uint32_t crc = Security::calculateCardCRC32(card);
    string dbType = passTypeToDb(card.cardType);
    string lvlStr = to_string(card.accessLevel);
    string stStr = to_string(card.status);
    string crcStr = to_string(crc);

    const char* cardParams[10] = {
        card.cardNumber.c_str(), empCode.c_str(), currentUser.c_str(), dbType.c_str(),
        lvlStr.c_str(), card.issueDate.c_str(), card.expiryDate.c_str(),
        stStr.c_str(), crcStr.c_str(), card.photoPath.c_str()
    };
    PGresult* cardRes = PQexecParams(conn,
        "INSERT INTO passes(pass_code, emp_code, owner_login, pass_type, level_code, "
        "issue_date, expiry_date, status, checksum, photo_path) "
        "VALUES($1, $2::int, $3, $4, $5::int, $6::date, $7::date, $8::smallint, $9::bigint, $10);",
        10, 0, cardParams, 0, 0, 0);


    if (cardRes == nullptr || PQresultStatus(cardRes) != PGRES_COMMAND_OK) {
        lastError = string("Ошибка добавления пропуска: ") + PQerrorMessage(conn);
        if (cardRes != nullptr) PQclear(cardRes);
        PQclear(PQexec(conn, "ROLLBACK;"));
        return false;
    }
    PQclear(cardRes);
    PQclear(PQexec(conn, "COMMIT;"));
    return true;
}

bool Database::updateCard(const string& oldCardNumber, const EmployeeCard& inputUpdated) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }

    string oldUpper = toUpperAscii(oldCardNumber);
    EmployeeCard updated = inputUpdated;
    updated.cardNumber = toUpperAscii(updated.cardNumber);

    int deptNum = getOrCreateDepartment(updated.department);
    if (deptNum < 0) return false;

    const char* findParams[1] = { oldUpper.c_str() };
    PGresult* findRes = PQexecParams(conn,
        "SELECT emp_code FROM passes WHERE pass_code = $1;", 1, 0, findParams, 0, 0, 0);
    if (findRes == nullptr || PQresultStatus(findRes) != PGRES_TUPLES_OK || PQntuples(findRes) == 0) {
        if (findRes != nullptr) PQclear(findRes);
        lastError = "Пропуск не найден.";
        return false;
    }
    string empCode = PQgetvalue(findRes, 0, 0);
    PQclear(findRes);

    PQclear(PQexec(conn, "BEGIN;"));

    string deptStr = to_string(deptNum);
    const char* empParams[5] = {
        updated.fullName.c_str(), deptStr.c_str(), updated.position.c_str(),
        updated.hireDate.c_str(), empCode.c_str()
    };
    PGresult* updEmp = PQexecParams(conn,
        "UPDATE employees SET full_name=$1, dept_num=$2::int, position=$3, hire_date=$4::date WHERE emp_code=$5::int;",
        5, 0, empParams, 0, 0, 0);
    if (updEmp == nullptr || PQresultStatus(updEmp) != PGRES_COMMAND_OK) {
        lastError = PQerrorMessage(conn);
        if (updEmp != nullptr) PQclear(updEmp);
        PQclear(PQexec(conn, "ROLLBACK;"));
        return false;
    }
    PQclear(updEmp);

    uint32_t crc = Security::calculateCardCRC32(updated);
    string dbType = passTypeToDb(updated.cardType);
    string lvlStr = to_string(updated.accessLevel);
    string stStr = to_string(updated.status);
    string crcStr = to_string(crc);

    const char* cardParams[9] = {
        updated.cardNumber.c_str(), dbType.c_str(), lvlStr.c_str(),
        updated.issueDate.c_str(), updated.expiryDate.c_str(), stStr.c_str(),
        crcStr.c_str(), updated.photoPath.c_str(), oldUpper.c_str()
    };
    PGresult* updCard = PQexecParams(conn,
        "UPDATE passes SET pass_code=$1, pass_type=$2, level_code=$3::int, "
        "issue_date=$4::date, expiry_date=$5::date, status=$6::smallint, checksum=$7::bigint, photo_path=$8 WHERE pass_code=$9;",
        9, 0, cardParams, 0, 0, 0);

    if (updCard == nullptr || PQresultStatus(updCard) != PGRES_COMMAND_OK) {
        lastError = PQerrorMessage(conn);
        if (updCard != nullptr) PQclear(updCard);
        PQclear(PQexec(conn, "ROLLBACK;"));
        return false;
    }
    PQclear(updCard);
    PQclear(PQexec(conn, "COMMIT;"));
    return true;
}

// Заблокировать или разблокировать пропуск
bool Database::setCardStatus(const string& cardNumber, int newStatus) {
    lastError.clear();
    EmployeeCard card = getCardByNumber(cardNumber);
    if (card.cardNumber.empty()) {
        if (lastError.empty()) {
            lastError = "Пропуск не найден.";
        }
        return false;
    }
    card.status = newStatus;
    return updateCard(card.cardNumber, card);
}

bool Database::deleteEmployeeByCard(const string& cardNumber) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }

    string upperCode = toUpperAscii(cardNumber);
    const char* params[1] = { upperCode.c_str() };

    PQclear(PQexec(conn, "BEGIN;"));

    PGresult* resEmp = PQexecParams(conn,
        "UPDATE employees SET is_deleted = TRUE WHERE emp_code = "
        "(SELECT emp_code FROM passes WHERE pass_code = $1);",
        1, 0, params, 0, 0, 0);
    if (resEmp == nullptr || PQresultStatus(resEmp) != PGRES_COMMAND_OK) {
        lastError = PQerrorMessage(conn);
        if (resEmp != nullptr) PQclear(resEmp);
        PQclear(PQexec(conn, "ROLLBACK;"));
        return false;
    }
    PQclear(resEmp);

    PGresult* resPass = PQexecParams(conn,
        "UPDATE passes SET status = 0 WHERE pass_code = $1;",
        1, 0, params, 0, 0, 0);
    if (resPass == nullptr || PQresultStatus(resPass) != PGRES_COMMAND_OK) {
        lastError = PQerrorMessage(conn);
        if (resPass != nullptr) PQclear(resPass);
        PQclear(PQexec(conn, "ROLLBACK;"));
        return false;
    }
    PQclear(resPass);
    PQclear(PQexec(conn, "COMMIT;"));
    return true;
}

vector<AccessPoint> Database::getAccessPoints() {
    vector<AccessPoint> points;
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return points;
    }

    PGresult* res = PQexec(conn,
        "SELECT point_code, name, zone, required_level, open_time, close_time "
        "FROM access_points ORDER BY point_code;");
    if (res == nullptr || PQresultStatus(res) != PGRES_TUPLES_OK) {
        lastError = PQerrorMessage(conn);
        if (res != nullptr) PQclear(res);
        return points;
    }

    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        AccessPoint ap;
        ap.code = PQgetvalue(res, i, 0);
        ap.name = PQgetvalue(res, i, 1);
        ap.zone = PQgetvalue(res, i, 2);
        ap.requiredLevel = stoi(PQgetvalue(res, i, 3));
        ap.openTime = PQgetvalue(res, i, 4);
        ap.closeTime = PQgetvalue(res, i, 5);
        points.push_back(ap);
    }
    PQclear(res);
    return points;
}

// Зафиксирование прохода 
string Database::registerPass(const string& cardNumber, const string& pointCode, const string& direction) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return "";
    }

    string upperCard = toUpperAscii(cardNumber);
    string upperPoint = toUpperAscii(pointCode);

    EmployeeCard card = getCardByNumber(upperCard);
    if (card.cardNumber.empty()) {
        if (lastError.empty()) {
            lastError = "Активный сотрудник с таким пропуском не найден.";
        }
        return "";
    }

    const char* pParams[1] = { upperPoint.c_str() };
    PGresult* pRes = PQexecParams(conn,
        "SELECT required_level, open_time, close_time FROM access_points WHERE point_code = $1;",
        1, 0, pParams, 0, 0, 0);
    if (pRes == nullptr || PQresultStatus(pRes) != PGRES_TUPLES_OK || PQntuples(pRes) == 0) {
        lastError = PQerrorMessage(conn);
        if (pRes != nullptr) PQclear(pRes);
        return "";
    }
    int reqLevel = stoi(PQgetvalue(pRes, 0, 0));
    string openTime = PQgetvalue(pRes, 0, 1);
    string closeTime = PQgetvalue(pRes, 0, 2);
    PQclear(pRes);

    // Проверка всех условий
    string today = Security::currentDateISO();
    string nowTime = Security::currentTimeISO();
    string dbDir = directionToDb(direction);
    string eventCode = "GRANTED";

    if (!Security::verifyCardCRC32(card)) {
        eventCode = "ALERT_CRC"; // Подделка CRC
    } else if (card.status != 1) {
        eventCode = "DENIED_BLOCKED";
    } else if (today < card.issueDate || today > card.expiryDate) {
        eventCode = "DENIED_EXPIRED";
    } else if (card.accessLevel < reqLevel) {
        eventCode = "DENIED_LEVEL";
    } else if (dbDir == "IN" && !Security::isTimeInInterval(nowTime, openTime, closeTime)) {
        eventCode = "DENIED_TIME";
    } else {
        // Запрет повторного прохода
        const char* lastParams[1] = { upperCard.c_str() };
        PGresult* lastRes = PQexecParams(conn,
            "SELECT direction FROM pass_journal "
            "WHERE pass_code = $1 AND event_code_str = 'GRANTED' "
            "ORDER BY event_time DESC, event_code DESC LIMIT 1;",
            1, 0, lastParams, 0, 0, 0);

        if (lastRes != nullptr && PQresultStatus(lastRes) == PGRES_TUPLES_OK) {
            if (PQntuples(lastRes) > 0) {
                string lastDir = PQgetvalue(lastRes, 0, 0);
                if (lastDir == "IN" && dbDir == "IN") {
                    eventCode = "DENIED_ANTIPASSBACK_IN";
                } else if (lastDir == "OUT" && dbDir == "OUT") {
                    eventCode = "DENIED_ANTIPASSBACK_OUT";
                }
            } else if (dbDir == "OUT") {
                eventCode = "DENIED_ANTIPASSBACK_OUT";
            }
        }
        if (lastRes != nullptr) PQclear(lastRes);
    }

    const char* logParams[4] = {
        upperCard.c_str(), upperPoint.c_str(), dbDir.c_str(), eventCode.c_str()
    };
    PGresult* logRes = PQexecParams(conn,
        "INSERT INTO pass_journal(pass_code, point_code, direction, event_code_str) "
        "VALUES($1, $2, $3, $4);",
        4, 0, logParams, 0, 0, 0);
    if (logRes == nullptr || PQresultStatus(logRes) != PGRES_COMMAND_OK) {
        lastError = PQerrorMessage(conn);
        if (logRes != nullptr) PQclear(logRes);
        return "";
    }
    PQclear(logRes);
    return eventTextFromDb(eventCode);
}

// Последние 30 событий из журнала
vector<PassEvent> Database::getRecentPassEvents() {
    vector<PassEvent> events;
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return events;
    }

    const char* sql =
        "SELECT TO_CHAR(j.event_time, 'YYYY-MM-DD HH24:MI:SS'), j.pass_code, e.full_name, "
        "j.point_code, a.name, j.direction, j.event_code_str "
        "FROM pass_journal j "
        "JOIN passes p ON j.pass_code = p.pass_code "
        "JOIN employees e ON p.emp_code = e.emp_code "
        "JOIN access_points a ON j.point_code = a.point_code "
        "WHERE p.owner_login = $1 " // Фильтр по владельцу
        "ORDER BY j.event_time DESC LIMIT 30;";
    const char* params[1] = { currentUser.c_str() };
    PGresult* res = PQexecParams(conn, sql, 1, 0, params, 0, 0, 0);
    if (res == nullptr || PQresultStatus(res) != PGRES_TUPLES_OK) {
        lastError = PQerrorMessage(conn);
        if (res != nullptr) PQclear(res);
        return events;
    }

    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        PassEvent ev;
        ev.eventTime = PQgetvalue(res, i, 0);
        ev.cardNumber = PQgetvalue(res, i, 1);
        ev.fullName = PQgetvalue(res, i, 2);
        ev.pointCode = PQgetvalue(res, i, 3);
        ev.pointName = PQgetvalue(res, i, 4);

        string rawDir = PQgetvalue(res, i, 5);
        string rawCode = PQgetvalue(res, i, 6);
        if (rawDir == "AUDIT") {
            ev.direction = "Аудит";
            ev.statusText = "Аудит ИБ: " + rawCode;
        } else {
            ev.direction = directionFromDb(rawDir);
            ev.statusText = eventTextFromDb(rawCode);
        }
        events.push_back(ev);
    }
    PQclear(res);
    return events;
}

SkudStats Database::getStatistics() {
    SkudStats stats{};
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return stats;
    }

    vector<EmployeeCard> cards = getAllCards();
    for (size_t i = 0; i < cards.size(); ++i) {
        if (cards[i].status == 1) {
            stats.totalActiveCards++;
        } else {
            stats.totalBlockedCards++;
        }
        if (cards[i].accessLevel >= 1 && cards[i].accessLevel <= 5) {
            stats.byLevel[cards[i].accessLevel - 1]++;
        }
    }

    // Проходы только для текущего пользователя
   const char* statsSql = 
        "SELECT j.event_code_str FROM pass_journal j "
        "JOIN passes p ON j.pass_code = p.pass_code "
        "WHERE p.owner_login = $1;"; //Фильтр по владельцу
    const char* statsParams[1] = { currentUser.c_str() };
    PGresult* res = PQexecParams(conn, statsSql, 1, 0, statsParams, 0, 0, 0);
    
    if (res == nullptr || PQresultStatus(res) != PGRES_TUPLES_OK) {
        lastError = PQerrorMessage(conn);
        if (res != nullptr) PQclear(res);
        return stats;
    }

    int rows = PQntuples(res);
    for (int i = 0; i < rows; ++i) {
        string ev = PQgetvalue(res, i, 0);
        if (ev == "GRANTED") {
            stats.totalPassGranted++;
        } else {
            stats.totalPassDenied++;
        }
    }
    PQclear(res);
    return stats;
}

bool Database::addAccessPoint(const AccessPoint& point) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }
    string upperCode = toUpperAscii(point.code);
    string lvlStr = to_string(point.requiredLevel);
    const char* params[6] = {
        upperCode.c_str(), point.name.c_str(), point.zone.c_str(),
        lvlStr.c_str(), point.openTime.c_str(), point.closeTime.c_str()
    };
    PGresult* res = PQexecParams(conn,
        "INSERT INTO access_points(point_code, name, zone, required_level, normal_level, open_time, close_time) "
        "VALUES($1, $2, $3, $4::int, $4::int, $5::time, $6::time);",
        6, 0, params, 0, 0, 0);
    if (res == nullptr || PQresultStatus(res) != PGRES_COMMAND_OK) {
        lastError = string("Ошибка добавления точки доступа: ") + PQerrorMessage(conn);
        if (res != nullptr) PQclear(res);
        return false;
    }
    PQclear(res);
    return true;
}

bool Database::updateAccessPoint(const string& oldCode, const AccessPoint& point) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }
    string oldUpper = toUpperAscii(oldCode);
    string newUpper = toUpperAscii(point.code);
    string lvlStr = to_string(point.requiredLevel);
    const char* params[7] = {
        newUpper.c_str(), point.name.c_str(), point.zone.c_str(),
        lvlStr.c_str(), point.openTime.c_str(), point.closeTime.c_str(), oldUpper.c_str()
    };
    PGresult* res = PQexecParams(conn,
        "UPDATE access_points SET point_code=$1, name=$2, zone=$3, required_level=$4::int, normal_level=$4::int, "
        "open_time=$5::time, close_time=$6::time WHERE point_code=$7;",
        7, 0, params, 0, 0, 0);
    if (res == nullptr || PQresultStatus(res) != PGRES_COMMAND_OK) {
        lastError = string("Ошибка обновления точки доступа: ") + PQerrorMessage(conn);
        if (res != nullptr) PQclear(res);
        return false;
    }
    PQclear(res);
    return true;
}

bool Database::deleteAccessPoint(const string& pointCode) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }
    string upperCode = toUpperAscii(pointCode);
    const char* params[1] = { upperCode.c_str() };
    PGresult* res = PQexecParams(conn,
        "DELETE FROM access_points WHERE point_code = $1;",
        1, 0, params, 0, 0, 0);
    if (res == nullptr || PQresultStatus(res) != PGRES_COMMAND_OK) {
        lastError = "Невозможно удалить точку доступа (возможно, по ней уже есть записи в журнале проходов).";
        if (res != nullptr) PQclear(res);
        return false;
    }
    PQclear(res);
    return true;
}

bool Database::setEmergencyMode(int mode) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }
    const char* sql = "UPDATE access_points SET required_level = normal_level;";
    if (mode == 1) {
        sql = "UPDATE access_points SET required_level = 1;"; // Эвакуация
    } else if (mode == 2) {
        sql = "UPDATE access_points SET required_level = 5;"; // Локдаун
    }
    PGresult* res = PQexec(conn, sql);
    if (res == nullptr || PQresultStatus(res) != PGRES_COMMAND_OK) {
        lastError = PQerrorMessage(conn);
        if (res != nullptr) PQclear(res);
        return false;
    }
    PQclear(res);
    return true;
}

vector<string> Database::getAllDepartments() {
    vector<string> depts;
    if (!isConnected()) return depts;
    const char* params[1] = { currentUser.c_str() };
    PGresult* res = PQexecParams(conn,
        "SELECT DISTINCT d.name FROM departments d "
        "JOIN employees e ON e.dept_num = d.dept_num "
        "JOIN passes p ON p.emp_code = e.emp_code "
        "WHERE e.is_deleted = FALSE AND p.owner_login = $1 ORDER BY d.name;",
        1, 0, params, 0, 0, 0);
    if (res != nullptr && PQresultStatus(res) == PGRES_TUPLES_OK) {
        int rows = PQntuples(res);
        for (int i = 0; i < rows; ++i) {
            depts.push_back(PQgetvalue(res, i, 0));
        }
    }
    if (res != nullptr) PQclear(res);
    return depts;
}

bool Database::updateDepartmentAccess(const string& deptName, int newLevel, int newStatus) {
    lastError.clear();
    if (!isConnected()) {
        lastError = "Нет подключения к базе данных.";
        return false;
    }
    vector<EmployeeCard> all = getAllCards();
    int updatedCount = 0;
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].department == deptName) {
            EmployeeCard c = all[i];
            if (newLevel >= 1 && newLevel <= 5) {
                c.accessLevel = newLevel;
            }
            if (newStatus == 0 || newStatus == 1) {
                c.status = newStatus;
            }
            if (!updateCard(c.cardNumber, c)) {
                return false;
            }
            updatedCount++;
        }
    }
    if (updatedCount == 0) {
        lastError = "В выбранном отделе нет активных пропусков.";
        return false;
    }
    return true;
}

vector<PersonInside> Database::getEmployeesInside() {
    vector<PersonInside> list;
    if (!isConnected()) return list;

    const char* sql =
        "SELECT DISTINCT ON (p.pass_code) p.pass_code, e.full_name, d.name, "
        "TO_CHAR(j.event_time, 'HH24:MI:SS'), a.name, j.direction "
        "FROM pass_journal j "
        "JOIN passes p ON j.pass_code = p.pass_code "
        "JOIN employees e ON p.emp_code = e.emp_code "
        "JOIN departments d ON e.dept_num = d.dept_num "
        "JOIN access_points a ON j.point_code = a.point_code "
        "WHERE j.event_code_str = 'GRANTED' AND e.is_deleted = FALSE AND p.owner_login = $1 "
        "ORDER BY p.pass_code, j.event_time DESC, j.event_code DESC;";

    const char* params[1] = { currentUser.c_str() };
    PGresult* res = PQexecParams(conn, sql, 1, 0, params, 0, 0, 0);
    if (res != nullptr && PQresultStatus(res) == PGRES_TUPLES_OK) {
        int rows = PQntuples(res);
        for (int i = 0; i < rows; ++i) {
            string lastDir = PQgetvalue(res, i, 5);
            if (lastDir == "IN") {
                PersonInside pi;
                pi.cardNumber = PQgetvalue(res, i, 0);
                pi.fullName = PQgetvalue(res, i, 1);
                pi.department = PQgetvalue(res, i, 2);
                pi.entryTime = PQgetvalue(res, i, 3);
                pi.pointName = PQgetvalue(res, i, 4);
                list.push_back(pi);
            }
        }
    }
    if (res != nullptr) PQclear(res);
    return list;
}

// Учёт рабочего времени
vector<WorkTimeRecord> Database::getWorkTimeSummary() {
    vector<WorkTimeRecord> list;
    if (!isConnected()) return list;

    const char* params[1] = { currentUser.c_str() };
    PGresult* res = PQexecParams(conn,
        "SELECT p.pass_code, e.full_name, d.name, "
        "TO_CHAR(MIN(j.event_time) FILTER (WHERE j.direction = 'IN' AND j.event_code_str = 'GRANTED'), 'HH24:MI:SS') AS first_in, "
        "COALESCE(TO_CHAR(MAX(j.event_time) FILTER (WHERE j.direction = 'OUT' AND j.event_code_str = 'GRANTED'), 'HH24:MI:SS'), 'На объекте') AS last_out, "
        "TO_CHAR(COALESCE(MAX(j.event_time) FILTER (WHERE j.direction = 'OUT' AND j.event_code_str = 'GRANTED'), CURRENT_TIMESTAMP) - "
        "MIN(j.event_time) FILTER (WHERE j.direction = 'IN' AND j.event_code_str = 'GRANTED'), 'HH24\" ч \"MI\" мин\"') AS dur "
        "FROM pass_journal j "
        "JOIN passes p ON j.pass_code = p.pass_code "
        "JOIN employees e ON p.emp_code = e.emp_code "
        "JOIN departments d ON e.dept_num = d.dept_num "
        "WHERE j.event_time::date = CURRENT_DATE AND j.event_code_str = 'GRANTED' AND p.owner_login = $1 "
        "GROUP BY p.pass_code, e.full_name, d.name "
        "HAVING MIN(j.event_time) FILTER (WHERE j.direction = 'IN') IS NOT NULL "
        "ORDER BY first_in ASC;",
        1, 0, params, 0, 0, 0);

    if (res != nullptr && PQresultStatus(res) == PGRES_TUPLES_OK) {
        int rows = PQntuples(res);
        for (int i = 0; i < rows; ++i) {
            WorkTimeRecord r;
            r.cardNumber = PQgetvalue(res, i, 0);
            r.fullName = PQgetvalue(res, i, 1);
            r.department = PQgetvalue(res, i, 2);
            r.firstIn = PQgetvalue(res, i, 3);
            r.lastOut = PQgetvalue(res, i, 4);
            r.durationStr = PQgetvalue(res, i, 5);
            list.push_back(r);
        }
    }
    if (res != nullptr) PQclear(res);
    return list;
}

// Фиксация административных действий ИБ
void Database::logSecurityAudit(const string& actionCode, const string& details) {
    if (!isConnected()) return;
    string msg = actionCode + " [" + currentUser + "]: " + details;
    if (msg.size() > 29) msg = msg.substr(0, 29);

    const char* params[2] = { msg.c_str(), currentUser.c_str() };
    PGresult* res = PQexecParams(conn,
        "INSERT INTO pass_journal(pass_code, point_code, direction, event_code_str) "
        "SELECT p.pass_code, (SELECT point_code FROM access_points LIMIT 1), 'AUDIT', $1 "
        "FROM passes p WHERE p.owner_login = $2 LIMIT 1;",
        2, 0, params, 0, 0, 0);
    if (res) PQclear(res);
}
