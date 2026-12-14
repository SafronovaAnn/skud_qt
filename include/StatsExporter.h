#ifndef STATS_EXPORTER_H
#define STATS_EXPORTER_H

#include "Database.h"
#include <string>

// Экспорт статистики в JSON
class StatsExporter {
public:
    static bool exportToJson(Database& db, const std::string& filePath);
};

#endif