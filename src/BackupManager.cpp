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
    const string host = getenv("DB_HOST") ? getenv("DB_HOST") : "db";
    const string port = getenv("DB_PORT") ? getenv("DB_PORT") : "5432";
    const string user = getenv("POSTGRES_USER") ? getenv("POSTGRES_USER") : "skud_admin";
    const string pass = getenv("POSTGRES_PASSWORD") ? getenv("POSTGRES_PASSWORD") : "skudpass";
    const string name = getenv("POSTGRES_DB") ? getenv("POSTGRES_DB") : "skud_db";

    QProcess process;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("PGPASSWORD", QString::fromStdString(pass)); // Безопасная передача пароля
    process.setProcessEnvironment(env);

    QStringList args;
    args << "--no-password"  // Не спрашивать пароль
         << "-h" << QString::fromStdString(host)
         << "-p" << QString::fromStdString(port)
         << "-U" << QString::fromStdString(user)
         << "-d" << QString::fromStdString(name)
         << "-f" << QString::fromStdString(filePath);

    process.start("/usr/bin/pg_dump", args);
    
    if (!process.waitForFinished(15000)) {
        process.kill();
        return false;
    }

    return (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0);
}