#include "BackupManager.h"
#include <QProcess>
#include <QProcessEnvironment>
#include <QStringList>
#include <cstdlib>
#include <filesystem>
#include <string>

using namespace std;

// Резервная копия БД
bool BackupManager::createSqlBackup(Database& db, const string& filePath) {
    if (!db.isConnected()) {
        return false;
    }

    filesystem::path p(filePath);
    if (p.has_parent_path()) {
        filesystem::create_directories(p.parent_path());
    }

    // Параметры подключения
    const char* host = getenv("DB_HOST") ? getenv("DB_HOST") : "db";
    const char* port = getenv("DB_PORT") ? getenv("DB_PORT") : "5432";
    const char* user = getenv("POSTGRES_USER") ? getenv("POSTGRES_USER") : "skud_admin";
    const char* pass = getenv("POSTGRES_PASSWORD") ? getenv("POSTGRES_PASSWORD") : "skudpass";
    const char* name = getenv("POSTGRES_DB") ? getenv("POSTGRES_DB") : "skud_db";

    QProcess process;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PGPASSWORD", QString::fromUtf8(pass)); // Безопасная передача пароля
    process.setProcessEnvironment(env);

    QStringList args;
    args << "--no-password"  // Не спрашивать пароль
         << "-h" << QString::fromUtf8(host)
         << "-p" << QString::fromUtf8(port)
         << "-U" << QString::fromUtf8(user)
         << "-d" << QString::fromUtf8(name)
         << "-f" << QString::fromStdString(filePath);

    process.start("/usr/bin/pg_dump", args);
    
    if (!process.waitForFinished(15000)) {
        process.kill();
        return false;
    }

    return (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0);
}