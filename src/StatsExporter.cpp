#include "StatsExporter.h"
#include "Security.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

// Экранирование спецсимволов
static string escapeJsonString(const string& input) {
    string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        char ch = input[i];
        switch (ch) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            default:
                // Код символа < 0x20 заменяем на \u00XX
                if (static_cast<unsigned char>(ch) < 0x20) {
                    char buf[8] = {0};
                    snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(ch));
                    out += buf;
                } else {
                    out.push_back(ch);
                }
                break;
        }
    }
    return out;
}

// Экспорт статистики и списка карт в JSON-файл
bool StatsExporter::exportToJson(Database& db, const string& filePath) {
    filesystem::path p(filePath);
    if (p.has_parent_path()) {
        filesystem::create_directories(p.parent_path());
    }

    SkudStats stats = db.getStatistics();
    vector<EmployeeCard> cards = db.getAllCards();

    ofstream out(filePath, ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "{\n"
        << "  \"generated_at\": \"" << Security::currentDateISO() << "T" << Security::currentTimeISO() << "\",\n"
        << "  \"cards_summary\": {\n"
        << "    \"total_active\": " << stats.totalActiveCards << ",\n"
        << "    \"total_blocked\": " << stats.totalBlockedCards << ",\n"
        << "    \"by_access_level\": {\n";

    for (size_t i = 0; i < ACCESS_LEVELS_COUNT; ++i) {
        out << "      \"level_" << (i + 1) << "\": " << stats.byLevel[i];
        if (i + 1 < ACCESS_LEVELS_COUNT) {
            out << ",";
        }
        out << "\n";
    }

    out << "    }\n"
        << "  },\n"
        << "  \"pass_events_summary\": {\n"
        << "    \"granted\": " << stats.totalPassGranted << ",\n"
        << "    \"denied\": " << stats.totalPassDenied << "\n"
        << "  },\n"
        << "  \"active_cards\": [\n";

    for (size_t i = 0; i < cards.size(); ++i) {
        out << "    {\n"
            << "      \"index\": " << (i + 1) << ",\n"
            << "      \"card_number\": \"" << escapeJsonString(cards[i].cardNumber) << "\",\n"
            << "      \"full_name\": \"" << escapeJsonString(cards[i].fullName) << "\",\n"
            << "      \"department\": \"" << escapeJsonString(cards[i].department) << "\",\n"
            << "      \"position\": \"" << escapeJsonString(cards[i].position) << "\",\n"
            << "      \"access_level\": " << cards[i].accessLevel << ",\n"
            << "      \"status\": \"" << (cards[i].status == 1 ? "active" : "blocked") << "\"\n"
            << "    }";
        if (i + 1 < cards.size()) {
            out << ",";
        }
        out << "\n";
    }

    out << "  ]\n}\n";
    return out.good();
}