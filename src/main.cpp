#include "Database.h"
#include "LoginWindow.h"
#include "MainWindow.h"
#include <QApplication>
#include <QMessageBox>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <thread>

using namespace std;

// Загрузка переменных из файла .env в системное окружение
static void loadEnvFile(const string& path) {
    ifstream file(path);
    if (!file.is_open()) return;

    string line;
    while (getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        size_t eqPos = line.find('=');
        if (eqPos == std::string::npos) continue;

        string key = line.substr(0, eqPos);
        string val = line.substr(eqPos + 1);
        if (!val.empty() && val.back() == '\r') {
            val.pop_back();
        }
        setenv(key.c_str(), val.c_str(), 0);
    }
}

// Формирование строки подключения для libpq
static string buildConnectionString() {
    string host = getenv("DB_HOST") ? getenv("DB_HOST") : "127.0.0.1";
    string port = getenv("DB_PORT") ? getenv("DB_PORT") : "5432";
    string name = getenv("POSTGRES_DB") ? getenv("POSTGRES_DB") : "skud_db";
    string user = getenv("POSTGRES_USER") ? getenv("POSTGRES_USER") : "skud_admin";
    string pass = getenv("POSTGRES_PASSWORD") ? getenv("POSTGRES_PASSWORD") : "";

    return "host=" + string(host) +
           " port=" + string(port) +
           " dbname=" + string(name) +
           " user=" + string(user) +
           " password=" + string(pass) +
           " connect_timeout=5";
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    loadEnvFile(".env");
    loadEnvFile("../.env");

    const int maxRetries = 10; // 10 попыток подключиться к БД
    string connStr = buildConnectionString();
    unique_ptr<Database> dbPtr;

    for (int attempt = 1; attempt <= maxRetries; ++attempt) {
        dbPtr = std::make_unique<Database>(connStr);
        if (dbPtr->isConnected()) {
            break;
        }
        if (attempt < maxRetries) {
            dbPtr.reset();
            this_thread::sleep_for(chrono::seconds(1)); // Пауза 1 секунда
        }
    }

    if (!dbPtr || !dbPtr->isConnected()) {
        string err = dbPtr ? dbPtr->getLastError() : "Нет ответа от сервера БД.";
        QMessageBox::critical(nullptr, "Ошибка подключения",
            "Не удалось подключиться к PostgreSQL:\n" + QString::fromStdString(err));
        return 1;
    }

    dbPtr->ensureDefaultAdmin();

    while (true) {
        // Окно авторизации
        LoginWindow loginWin(*dbPtr);
        if (loginWin.exec() != QDialog::Accepted) {
            return 0;
        }

        // Сохранение имени пользователя
        QString currentUser = loginWin.getLoggedInUserName();
        dbPtr->setCurrentUser(currentUser.toStdString());

        // Главное окно
        MainWindow mainWin(*dbPtr);
        mainWin.setUser(currentUser); 
        mainWin.show();
        
        // События главного окна
        int rc = app.exec(); 

        if (rc != 100) {
            break; 
        }
    }
    
    return 0;
}
