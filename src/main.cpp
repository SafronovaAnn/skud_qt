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

// Загрузка переменных из файла .env в системное окружение
static void loadEnvFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        size_t eqPos = line.find('=');
        if (eqPos == std::string::npos) continue;

        std::string key = line.substr(0, eqPos);
        std::string val = line.substr(eqPos + 1);
        if (!val.empty() && val.back() == '\r') {
            val.pop_back();
        }
        setenv(key.c_str(), val.c_str(), 0);
    }
}

// Формирование строки подключения для libpq
static std::string buildConnectionString() {
    const char* host = std::getenv("DB_HOST") ? std::getenv("DB_HOST") : "127.0.0.1";
    const char* port = std::getenv("DB_PORT") ? std::getenv("DB_PORT") : "5432";
    const char* name = std::getenv("POSTGRES_DB") ? std::getenv("POSTGRES_DB") : "skud_db";
    const char* user = std::getenv("POSTGRES_USER") ? std::getenv("POSTGRES_USER") : "skud_admin";
    const char* pass = std::getenv("POSTGRES_PASSWORD") ? std::getenv("POSTGRES_PASSWORD") : "";

    return "host=" + std::string(host) +
           " port=" + std::string(port) +
           " dbname=" + std::string(name) +
           " user=" + std::string(user) +
           " password=" + std::string(pass) +
           " connect_timeout=5";
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    loadEnvFile(".env");
    loadEnvFile("../.env");

    const int maxRetries = 10; // 10 попыток подключиться к БД
    std::string connStr = buildConnectionString();
    std::unique_ptr<Database> dbPtr;

    for (int attempt = 1; attempt <= maxRetries; ++attempt) {
        dbPtr = std::make_unique<Database>(connStr);
        if (dbPtr->isConnected()) {
            break;
        }
        if (attempt < maxRetries) {
            dbPtr.reset();
            std::this_thread::sleep_for(std::chrono::seconds(1)); // Пауза 1 секунда
        }
    }

    if (!dbPtr || !dbPtr->isConnected()) {
        std::string err = dbPtr ? dbPtr->getLastError() : "Нет ответа от сервера БД.";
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
