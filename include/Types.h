#ifndef TYPES_H
#define TYPES_H

#include <cstddef>
#include <cstdint>
#include <string>

const std::size_t ACCESS_LEVELS_COUNT = 5;

// Карточка сотрудника
struct EmployeeCard {
    std::string cardNumber;
    std::string fullName;
    std::string department;
    std::string position;
    std::string hireDate;
    std::string cardType;
    int accessLevel = 1;
    std::string zoneDescription;
    std::string issueDate;
    std::string expiryDate;
    int status = 1;
    std::uint32_t checksum = 0;
    std::string photoPath;
};

// Событие
struct PassEvent {
    std::string eventTime;
    std::string cardNumber;
    std::string fullName;
    std::string pointCode;
    std::string pointName;
    std::string direction;
    std::string statusText;
};

// Точка доступа
struct AccessPoint {
    std::string code;
    std::string name;
    std::string zone;
    int requiredLevel = 1;
    std::string openTime;
    std::string closeTime;
    int normalLevel = 1;
};

// Общая статистика
struct SkudStats {
    int byLevel[ACCESS_LEVELS_COUNT] = {0};
    int totalActiveCards = 0;
    int totalBlockedCards = 0;
    int totalPassGranted = 0;
    int totalPassDenied = 0;
};

// Сейчас в здании
struct PersonInside {
    std::string cardNumber;
    std::string fullName;
    std::string department;
    std::string entryTime;
    std::string pointName;
};

// Запись учёта рабочего времени за смену
struct WorkTimeRecord {
    std::string cardNumber;
    std::string fullName;
    std::string department;
    std::string firstIn;
    std::string lastOut;
    std::string durationStr;
};

#endif