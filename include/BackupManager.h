#ifndef BACKUP_MANAGER_H
#define BACKUP_MANAGER_H

#include "Database.h"
#include <string>

class BackupManager {
public:
    static bool createSqlBackup(Database& db, const std::string& filePath);
};

#endif