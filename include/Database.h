#ifndef DATABASE_H
#define DATABASE_H

#include "Types.h"
#include <libpq-fe.h>
#include <string>
#include <vector>

// Работа с базой данных PostgreSQL
class Database {
public:
    Database(const std::string& connInfo);
    ~Database();

    bool isConnected() const;
    std::string getLastError() const;
    PGconn* getConnection() const;

    bool hasAnyAdmin();
    void ensureDefaultAdmin();
    void setCurrentUser(const std::string& login);
    bool registerAdmin(const std::string& fullName, const std::string& department,
                       const std::string& position, const std::string& login, const std::string& password);
    bool checkLogin(const std::string& login, const std::string& password);

    std::vector<EmployeeCard> getAllCards(const std::string& searchFilter = "");
    EmployeeCard getCardByNumber(const std::string& cardNumber);
    bool addEmployeeWithCard(const EmployeeCard& card);
    bool updateCard(const std::string& oldCardNumber, const EmployeeCard& updated);
    bool setCardStatus(const std::string& cardNumber, int newStatus);
    bool deleteEmployeeByCard(const std::string& cardNumber);

    std::vector<AccessPoint> getAccessPoints();
    std::string registerPass(const std::string& cardNumber, const std::string& pointCode, const std::string& direction);
    std::vector<PassEvent> getRecentPassEvents();

    SkudStats getStatistics();

private:
    PGconn* conn;
    std::string lastError;
    std::string currentUser = "admin";

    int getOrCreateDepartment(const std::string& deptName);
};

#endif