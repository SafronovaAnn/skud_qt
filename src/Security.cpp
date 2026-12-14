#include "Security.h"
#include <cctype>
#include <chrono>
#include <cstring>
#include <ctime>
#include <random>
#include <vector>

using namespace std;

const size_t SHA_ROUNDS = 64;
const size_t SHA_WORDS  = 8;

// Таблица констант для SHA-256
static const uint32_t SHA_K[SHA_ROUNDS] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

static uint32_t rightRotate(uint32_t value, uint32_t bits) {
    return (value >> bits) | (value << (32 - bits));
}

static string bytesToHex(const uint8_t* data, size_t len) {
    const char hexDigits[] = "0123456789abcdef";
    string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out.push_back(hexDigits[(data[i] >> 4) & 0x0F]);
        out.push_back(hexDigits[data[i] & 0x0F]);
    }
    return out;
}

// Вычисление SHA-256 хэша
static void computeSha256(const uint8_t* data, size_t len, uint8_t outHash[HASH_BYTES]) {
    uint32_t h[SHA_WORDS] = {
        0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
        0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19
    };

    size_t paddedLen = len + 1;
    while ((paddedLen % SHA_ROUNDS) != 56) {
        paddedLen++;
    }
    paddedLen += SHA_WORDS;

    vector<uint8_t> msg(paddedLen, 0);
    if (len > 0) {
        memcpy(msg.data(), data, len);
    }
    msg[len] = 0x80;

    uint64_t bitLen = static_cast<uint64_t>(len) * 8u;
    for (size_t i = 0; i < SHA_WORDS; ++i) {
        msg[paddedLen - SHA_WORDS + i] = static_cast<uint8_t>((bitLen >> ((7 - i) * 8)) & 0xFFu);
    }

    for (size_t chunk = 0; chunk < paddedLen; chunk += SHA_ROUNDS) {
        uint32_t w[SHA_ROUNDS] = {0};
        for (size_t i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(msg[chunk + i * 4]) << 24) |
                   (static_cast<uint32_t>(msg[chunk + i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(msg[chunk + i * 4 + 2]) << 8) |
                   static_cast<uint32_t>(msg[chunk + i * 4 + 3]);
        }
        for (size_t i = 16; i < SHA_ROUNDS; ++i) {
            uint32_t s0 = rightRotate(w[i - 15], 7) ^ rightRotate(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rightRotate(w[i - 2], 17) ^ rightRotate(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];

        for (size_t i = 0; i < SHA_ROUNDS; ++i) {
            uint32_t S1 = rightRotate(e, 6) ^ rightRotate(e, 11) ^ rightRotate(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t t1 = hh + S1 + ch + SHA_K[i] + w[i];
            uint32_t S0 = rightRotate(a, 2) ^ rightRotate(a, 13) ^ rightRotate(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;

            hh = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }

        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }

    for (size_t i = 0; i < SHA_WORDS; ++i) {
        outHash[i * 4] = static_cast<uint8_t>((h[i] >> 24) & 0xFFu);
        outHash[i * 4 + 1] = static_cast<uint8_t>((h[i] >> 16) & 0xFFu);
        outHash[i * 4 + 2] = static_cast<uint8_t>((h[i] >> 8) & 0xFFu);
        outHash[i * 4 + 3] = static_cast<uint8_t>(h[i] & 0xFFu);
    }
}

// Генерация случайной соли (16 байт в HEX)
string Security::generateSaltHex() {
    uint8_t salt[SALT_BYTES] = {0};
    random_device rd;
    uint32_t timeSeed = static_cast<uint32_t>(
        chrono::steady_clock::now().time_since_epoch().count()
    );
    mt19937 gen(rd() ^ timeSeed);
    uniform_int_distribution<int> dist(0, 255);

    for (size_t i = 0; i < SALT_BYTES; ++i) {
        salt[i] = static_cast<uint8_t>(dist(gen));
    }
    return bytesToHex(salt, SALT_BYTES);
}

// Хэширование пароля
string Security::hashPasswordHex(const string& saltHex, const string& password) {
    string combined = saltHex + password;
    uint8_t rawHash[HASH_BYTES] = {0};
    computeSha256(reinterpret_cast<const uint8_t*>(combined.data()), combined.size(), rawHash);
    return bytesToHex(rawHash, HASH_BYTES);
}

// Обновление CRC32 для строки
static void updateCrcString(uint32_t& crc, const string& str) {
    for (size_t i = 0; i < str.size(); ++i) {
        crc ^= static_cast<unsigned char>(str[i]);
        for (int k = 0; k < 8; ++k) {
            if ((crc & 1u) != 0) {
                crc = (crc >> 1) ^ 0xEDB88320u;
            } else {
                crc = (crc >> 1);
            }
        }
    }
}

// Расчет CRC32 для полей карты
uint32_t Security::calculateCardCRC32(const EmployeeCard& card) {
    uint32_t crc = 0xFFFFFFFFu;
    updateCrcString(crc, card.cardNumber);
    updateCrcString(crc, card.fullName);
    updateCrcString(crc, card.cardType);
    updateCrcString(crc, to_string(card.accessLevel));
    updateCrcString(crc, card.issueDate);
    updateCrcString(crc, card.expiryDate);
    updateCrcString(crc, to_string(card.status));
    return ~crc;
}

bool Security::verifyCardCRC32(const EmployeeCard& card) {
    return card.checksum == calculateCardCRC32(card);
}

// Проверка на високосный год
static bool isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int daysInMonth(int year, int month) {
    const size_t monthsCount = 12;
    static const int days[monthsCount] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeapYear(year)) {
        return 29;
    }
    return days[month - 1];
}

bool Security::isValidDateISO(const string& dateStr) {
    const size_t dash1 = 4;
    const size_t dash2 = 7;
    if (dateStr.size() != 10 || dateStr[dash1] != '-' || dateStr[dash2] != '-') {
        return false;
    }
    for (size_t i = 0; i < dateStr.size(); ++i) {
        if (i == dash1 || i == dash2) continue;
        if (!isdigit(static_cast<unsigned char>(dateStr[i]))) {
            return false;
        }
    }
    int year = stoi(dateStr.substr(0, 4));
    int mon  = stoi(dateStr.substr(5, 2));
    int day  = stoi(dateStr.substr(8, 2));
    if (year < 1990 || year > 2050 || mon < 1 || mon > 12) {
        return false;
    }
    return (day >= 1 && day <= daysInMonth(year, mon));
}

string Security::currentDateISO() {
    time_t now = time(nullptr);
    char buf[16] = {0};
    strftime(buf, sizeof(buf), "%Y-%m-%d", localtime(&now));
    return string(buf);
}

string Security::currentTimeISO() {
    time_t now = time(nullptr);
    char buf[16] = {0};
    strftime(buf, sizeof(buf), "%H:%M:%S", localtime(&now));
    return string(buf);
}

bool Security::isTimeInInterval(const string& nowTime, const string& openTime, const string& closeTime) {
    if (openTime <= closeTime) {
        return (nowTime >= openTime && nowTime <= closeTime);
    }
    return (nowTime >= openTime || nowTime <= closeTime);
}