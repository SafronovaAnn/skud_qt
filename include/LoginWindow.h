#ifndef LOGIN_WINDOW_H
#define LOGIN_WINDOW_H

#include "Database.h"
#include <QDialog>
#include <QLineEdit>
#include <QStackedWidget>

// Окно авторизации
class LoginWindow : public QDialog {
    Q_OBJECT
public:
    LoginWindow(Database& dbRef, QWidget* parent = nullptr);
    // Получение логина
    QString getLoggedInUserName() const { 
        return lastLogin;
    }

private slots:
    void handleLogin();
    void handleRegister();

private:
    QString lastLogin;
    Database& db;
    QStackedWidget* stack; // Переключатель страниц

    // Поля для входа
    QLineEdit* loginEdit;
    QLineEdit* passEdit;

    // Поля для регистрации
    QLineEdit* regNameEdit;
    QLineEdit* regDeptEdit;
    QLineEdit* regPosEdit;
    QLineEdit* regLoginEdit;
    QLineEdit* regPassEdit;
    QLineEdit* regPassConfirmEdit;
};

#endif