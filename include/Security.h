#ifndef SECURITY_H
#define SECURITY_H

#include "Types.h"
#include <cstddef>
#include <cstdint>
#include <string>

// Константы генерации соли и хэша (байт)
const std::size_t SALT_BYTES = 16;
const std::size_t HASH_BYTES = 32;

// Шифрование, проверка дат
class Security {
public:
    static std::string generateSaltHex();
    static std::string hashPasswordHex(const std::string& saltHex, const std::string& password);

    static std::uint32_t calculateCardCRC32(const EmployeeCard& card);
    static bool verifyCardCRC32(const EmployeeCard& card);

    static bool isValidDateISO(const std::string& dateStr);
    static std::string currentDateISO();
    static std::string currentTimeISO();
    static bool isTimeInInterval(const std::string& nowTime, const std::string& openTime, const std::string& closeTime);
};

#endif