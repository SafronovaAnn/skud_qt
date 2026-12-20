#include "LoginWindow.h"
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

static bool isValidPersonName(const QString& name) {
    QRegularExpression rx("^[А-ЯЁA-Z][а-яёa-z]+(-[А-ЯЁA-Z][а-яёa-z]+)?(\\s+[А-ЯЁA-Z][а-яёa-z]+(-[А-ЯЁA-Z][а-яёa-z]+)?){1,3}$");
    return rx.match(name.trimmed()).hasMatch();
}

// Окно авторизации
LoginWindow::LoginWindow(Database& dbRef, QWidget* parent)
    : QDialog(parent), db(dbRef) {
    setWindowTitle("ПО «СКУД-Учёт»: Авторизация");
    setMinimumWidth(440);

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
    loginEdit->setPlaceholderText("Введите логин...");
    passEdit = new QLineEdit(this);
    passEdit->setPlaceholderText("Введите пароль...");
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
    regForm->addRow(new QLabel("Регистрация новой учётной записи", this));

    regNameEdit = new QLineEdit(this);
    regNameEdit->setPlaceholderText("Например: Иванов Иван Иванович");
    regNameEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁёA-Za-z\\s-]+$"), this));

    regDeptEdit = new QLineEdit("Отдел ИБ", this);
    regDeptEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁёA-Za-z0-9\\s.,№-]+$"), this));

    regPosEdit = new QLineEdit("Администратор СКУД", this);
    regPosEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁёA-Za-z0-9\\s.,№-]+$"), this));

    regRoleCombo = new QComboBox(this);
    regRoleCombo->addItem("Администратор ИБ", "admin");
    regRoleCombo->addItem("Дежурный оператор", "operator");

    regLoginEdit = new QLineEdit(this);
    regLoginEdit->setPlaceholderText("Латиница и цифры (от 3 символов)");
    regLoginEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[A-Za-z0-9_-]{1,32}$"), this));

    regPassEdit = new QLineEdit(this);
    regPassEdit->setEchoMode(QLineEdit::Password);
    regPassConfirmEdit = new QLineEdit(this);
    regPassConfirmEdit->setEchoMode(QLineEdit::Password);

    regForm->addRow("ФИО сотрудника:", regNameEdit);
    regForm->addRow("Отдел:", regDeptEdit);
    regForm->addRow("Должность:", regPosEdit);
    regForm->addRow("Роль в системе:", regRoleCombo);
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
        lastRole = QString::fromStdString(db.getUserRole(login.toStdString()));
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
    QString role = regRoleCombo->currentData().toString();
    QString login = regLoginEdit->text().trimmed();
    QString pass = regPassEdit->text();
    QString confirmPass = regPassConfirmEdit->text();

    if (name.isEmpty() || dept.isEmpty() || pos.isEmpty() || login.isEmpty()) {
        QMessageBox::warning(this, "Ошибка ввода", "Заполните все поля.");
        return;
    }
    if (!isValidPersonName(name)) {
        QMessageBox::warning(this, "Ошибка в ФИО",
            "Введите корректные Фамилию и Имя (минимум 2 слова с заглавной буквы, только буквы и дефис).\nПример: Иванов Иван Иванович");
        regNameEdit->setFocus();
        return;
    }
    if (dept.size() < 2 || pos.size() < 2) {
        QMessageBox::warning(this, "Ошибка ввода", "Название отдела и должности должно содержать минимум 2 символа.");
        return;
    }
    if (login.size() < 3) {
        QMessageBox::warning(this, "Ошибка ввода", "Логин должен содержать минимум 3 символа (латиница, цифры, _ или -).");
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
                         login.toStdString(), pass.toStdString(), role.toStdString())) {
        lastLogin = login;
        lastRole = role;
        QMessageBox::information(this, "Готово", "Пользователь успешно зарегистрирован.");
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