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
    app.setStyleSheet(
        "QWidget { font-family: 'Segoe UI', 'DejaVu Sans', sans-serif; font-size: 13px; color: #1e293b; }"
        "QMainWindow, QDialog { background-color: #f1f5f9; }"
        "QTabWidget::pane { border: 1px solid #cbd5e1; background: #ffffff; border-radius: 6px; }"
        "QTabBar::tab { background: #e2e8f0; color: #334155; border: 1px solid #cbd5e1; border-bottom: none; padding: 8px 10px; margin-right: 4px; border-top-left-radius: 6px; border-top-right-radius: 6px; font-weight: bold; font-size: 12px; }"
        "QTabBar::tab:selected { background: #005A32; color: #ffffff; }"
        "QGroupBox { font-weight: bold; border: 1px solid #cbd5e1; border-radius: 6px; margin-top: 10px; padding-top: 14px; background: #ffffff; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; color: #005A32; }"
        "QLineEdit, QComboBox, QSpinBox, QDateEdit, QTimeEdit { padding: 6px 8px; border: 1px solid #94a3b8; border-radius: 4px; background: #ffffff; }"
        "QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDateEdit:focus, QTimeEdit:focus { border: 2px solid #005A32; }"
        "QPushButton { background-color: #005A32; color: #ffffff; border: none; border-radius: 5px; padding: 7px 14px; font-weight: bold; }"
        "QPushButton:hover { background-color: #007a44; }"
        "QPushButton:disabled { background-color: #94a3b8; color: #e2e8f0; }"
        "QTableWidget { border: 1px solid #cbd5e1; gridline-color: #e2e8f0; selection-background-color: #dcfce7; selection-color: #0f172a; }"
        "QHeaderView::section { background-color: #f8fafc; color: #0f172a; font-weight: bold; padding: 6px; border: none; border-bottom: 2px solid #cbd5e1; }"
    );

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
        mainWin.setUserRole(loginWin.getLoggedInUserRole());
        mainWin.show();
        
        // События главного окна
        int rc = app.exec(); 

        if (rc != 100) {
            break; 
        }
    }
    
    return 0;
}
