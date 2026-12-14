#include "LoginWindow.h"
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

// Окно авторизации
LoginWindow::LoginWindow(Database& dbRef, QWidget* parent)
    : QDialog(parent), db(dbRef) {
    setWindowTitle("ПО «СКУД-Учёт»: Авторизация");
    setMinimumWidth(420);

    QVBoxLayout* rootLayout = new QVBoxLayout(this);
    QLabel* titleLabel = new QLabel("<b>ПО «СКУД-Учёт»: Система контроля и управления доступом</b>", this);
    titleLabel->setAlignment(Qt::AlignCenter);
    rootLayout->addWidget(titleLabel);

    stack = new QStackedWidget(this);
    rootLayout->addWidget(stack);

    // Страницв входа
    QWidget* loginPage = new QWidget(this);
    QFormLayout* loginForm = new QFormLayout(loginPage);
    loginEdit = new QLineEdit(this);
    passEdit = new QLineEdit(this);
    passEdit->setEchoMode(QLineEdit::Password); // Скрытие пароля

    loginForm->addRow("Логин администратора:", loginEdit);
    loginForm->addRow("Пароль:", passEdit);

    QPushButton* loginBtn = new QPushButton("Войти в систему", this);
    loginBtn->setDefault(true);
    connect(loginBtn, &QPushButton::clicked, this, &LoginWindow::handleLogin);
    loginForm->addRow(loginBtn);

    QPushButton* goToRegBtn = new QPushButton("Создать нового пользователя", this);
    connect(goToRegBtn, &QPushButton::clicked, this, [this]() {
        stack->setCurrentIndex(1); // Переключение на страницу регистрации
    });
    loginForm->addRow(goToRegBtn);

    stack->addWidget(loginPage);

    // Страница регистрации
    QWidget* regPage = new QWidget(this);
    QFormLayout* regForm = new QFormLayout(regPage);
    regForm->addRow(new QLabel("Первичная настройка: зарегистрируйте администратора", this));

    regNameEdit = new QLineEdit(this);
    regDeptEdit = new QLineEdit("Отдел ИБ", this);
    regPosEdit = new QLineEdit("Администратор СКУД", this);
    regLoginEdit = new QLineEdit("admin", this);
    regPassEdit = new QLineEdit(this);
    regPassEdit->setEchoMode(QLineEdit::Password);
    regPassConfirmEdit = new QLineEdit(this);
    regPassConfirmEdit->setEchoMode(QLineEdit::Password);

    regForm->addRow("ФИО сотрудника:", regNameEdit);
    regForm->addRow("Отдел:", regDeptEdit);
    regForm->addRow("Должность:", regPosEdit);
    regForm->addRow("Логин:", regLoginEdit);
    regForm->addRow("Пароль (мин. 4 симв.):", regPassEdit);
    regForm->addRow("Повторите пароль:", regPassConfirmEdit);

    QPushButton* regBtn = new QPushButton("Сохранить и войти", this);
    connect(regBtn, &QPushButton::clicked, this, &LoginWindow::handleRegister);
    regForm->addRow(regBtn);

    QPushButton* backToLoginBtn = new QPushButton("Назад ко входу", this);
    connect(backToLoginBtn, &QPushButton::clicked, this, [this]() {
        stack->setCurrentIndex(0); // Возвращение на страницу входа
    });
    regForm->addRow(backToLoginBtn);

    stack->addWidget(regPage);

    if (!db.isConnected()) {
        QMessageBox::critical(this, "Ошибка подключения", "Отсутствует соединение с базой данных.");
        loginBtn->setEnabled(false);
        regBtn->setEnabled(false);
        return;
    }

    stack->setCurrentIndex(0);
}

// Обработка кнопки "Войти"
void LoginWindow::handleLogin() {
    if (!db.isConnected()) {
        QMessageBox::critical(this, "Ошибка БД", "Нет подключения к базе данных.");
        return;
    }

    QString login = loginEdit->text().trimmed();
    QString pass = passEdit->text();

    if (login.isEmpty() || pass.isEmpty()) {
        QMessageBox::warning(this, "Ошибка ввода", "Введите логин и пароль.");
        return;
    }

    // Проверка логина и пароля через БД
    if (db.checkLogin(login.toStdString(), pass.toStdString())) {
        lastLogin = login;
        accept();
    } else {
        passEdit->clear();
        QString err = QString::fromStdString(db.getLastError());
        if (err.isEmpty()) {
            err = "Неверный логин или пароль.";
        }
        QMessageBox::critical(this, "Отказ в доступе", err);
    }
}

// Регистрация
void LoginWindow::handleRegister() {
    if (!db.isConnected()) {
        QMessageBox::critical(this, "Ошибка БД", "Нет подключения к базе данных.");
        return;
    }

    QString name = regNameEdit->text().trimmed();
    QString dept = regDeptEdit->text().trimmed();
    QString pos = regPosEdit->text().trimmed();
    QString login = regLoginEdit->text().trimmed();
    QString pass = regPassEdit->text();
    QString confirmPass = regPassConfirmEdit->text();

    if (name.isEmpty() || dept.isEmpty() || pos.isEmpty() || login.isEmpty()) {
        QMessageBox::warning(this, "Ошибка ввода", "Заполните все поля.");
        return;
    }
    if (pass.size() < 4) {
        QMessageBox::warning(this, "Ошибка ввода", "Пароль должен содержать минимум 4 символа.");
        return;
    }
    if (pass != confirmPass) {
        regPassConfirmEdit->clear();
        QMessageBox::warning(this, "Ошибка ввода", "Введённые пароли не совпадают.");
        return;
    }

    // Регистрация через БД
    if (db.registerAdmin(name.toStdString(), dept.toStdString(), pos.toStdString(),
                         login.toStdString(), pass.toStdString())) {
        lastLogin = login;
        QMessageBox::information(this, "Готово", "Администратор успешно зарегистрирован.");
        accept();
    } else {
        QString err = QString::fromStdString(db.getLastError());
        if (err.contains("duplicate key") || err.contains("already exists")) {
            QMessageBox::warning(this, "Ошибка регистрации", "Пользователь с таким логином уже существует.\nПридумайте другой логин.");
        } else {
            QMessageBox::critical(this, "Ошибка БД", err);
        }
    }
}