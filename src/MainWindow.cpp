#include "MainWindow.h"
#include "BackupManager.h"
#include "Security.h"
#include "StatsExporter.h"
#include <QDateEdit>
#include <QDate>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include <vector>

// Главное окно
MainWindow::MainWindow(Database& dbRef, QWidget* parent)
    : QMainWindow(parent), db(dbRef) {
    setupUi();
    refreshCardsTable();
    refreshEventsAndPoints();
    refreshStatistics();
}

// Весь интерфейс
void MainWindow::setupUi() {
    setWindowTitle("ПО «СКУД-Учёт»: Автоматизированное рабочее место");
    resize(1280, 800);

    QWidget* centralWidget = new QWidget(this);
    QVBoxLayout* mainLayout = new QVBoxLayout(centralWidget);

    titleLabel = new QLabel("ПО «СКУД-Учёт»: Система контроля и управления доступом", this);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("font-size: 20px; font-weight: bold; color: #2c3e50; padding: 10px; background-color: #ecf0f1;");
    mainLayout->addWidget(titleLabel);

    QTabWidget* tabs = new QTabWidget(this);
    mainLayout->addWidget(tabs);

    setCentralWidget(centralWidget);

    // Вкладка 1 Сотрудники
    QWidget* cardsTab = new QWidget(this);
    QVBoxLayout* cardsLayout = new QVBoxLayout(cardsTab);

    QHBoxLayout* topBar = new QHBoxLayout();
    searchEdit = new QLineEdit(this);
    searchEdit->setPlaceholderText("Поиск по номеру пропуска...");

    searchTimer = new QTimer(this);
    searchTimer->setSingleShot(true);
    searchTimer->setInterval(300);
    connect(searchEdit, &QLineEdit::textChanged, searchTimer, QOverload<>::of(&QTimer::start));
    connect(searchTimer, &QTimer::timeout, this, &MainWindow::refreshCardsTable);

    QPushButton* addBtn = new QPushButton("Добавить пропуск", this);
    QPushButton* editBtn = new QPushButton("Изменить", this);
    QPushButton* blockBtn = new QPushButton("Блок / Разблок", this);
    QPushButton* delBtn = new QPushButton("Удалить", this);

    connect(addBtn, &QPushButton::clicked, this, &MainWindow::handleAddCard);
    connect(editBtn, &QPushButton::clicked, this, &MainWindow::handleEditCard);
    connect(blockBtn, &QPushButton::clicked, this, &MainWindow::handleToggleBlockCard);
    connect(delBtn, &QPushButton::clicked, this, &MainWindow::handleDeleteCard);

    topBar->addWidget(searchEdit);
    topBar->addWidget(addBtn);
    topBar->addWidget(editBtn);
    topBar->addWidget(blockBtn);
    topBar->addWidget(delBtn);
    cardsLayout->addLayout(topBar);

    cardsTable = new QTableWidget(this);
    cardsTable->setColumnCount(9);
    cardsTable->setHorizontalHeaderLabels({
        "№", "Номер пропуска", "ФИО", "Отдел", "Должность",
        "Тип пропуска", "Уровень", "Срок действия", "Статус"
    });
    
    cardsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    cardsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    cardsTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);

    cardsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    cardsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    cardsTable->setWordWrap(true);
    cardsTable->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    cardsTable->verticalHeader()->setVisible(false);
    
    cardsLayout->addWidget(cardsTable);
    tabs->addTab(cardsTab, "Сотрудники и пропуска");

    // Вкладка 2 Журнал проходов
    QWidget* passTab = new QWidget(this);
    QVBoxLayout* passLayout = new QVBoxLayout(passTab);

    QGroupBox* simBox = new QGroupBox("Регистрация прохода через точку доступа", this);
    QHBoxLayout* simLayout = new QHBoxLayout(simBox);

    passCardCombo = new QComboBox(this);
    pointCombo = new QComboBox(this);
    directionCombo = new QComboBox(this);
    directionCombo->addItems({"Вход", "Выход"});
    QPushButton* passBtn = new QPushButton("Зафиксировать проход", this);
    connect(passBtn, &QPushButton::clicked, this, &MainWindow::handleRegisterPass);

    simLayout->addWidget(new QLabel("Пропуск:", this));
    simLayout->addWidget(passCardCombo, 2);
    simLayout->addWidget(new QLabel("Точка доступа:", this));
    simLayout->addWidget(pointCombo, 2);
    simLayout->addWidget(new QLabel("Направление:", this));
    simLayout->addWidget(directionCombo, 1);
    simLayout->addWidget(passBtn);
    passLayout->addWidget(simBox);

    eventsTable = new QTableWidget(this);
    eventsTable->setColumnCount(6);
    eventsTable->setHorizontalHeaderLabels({
        "№", "Дата и время", "Номер пропуска", "ФИО сотрудника", "Точка доступа", "Событие"
    });

    eventsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    eventsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    eventsTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    eventsTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);

    eventsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    eventsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    eventsTable->setWordWrap(true); 
    eventsTable->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    eventsTable->verticalHeader()->setVisible(false); 

    connect(eventsTable, &QTableWidget::itemSelectionChanged, this, &MainWindow::handleEventRowSelected);
    passLayout->addWidget(eventsTable, 3);

    QGroupBox* infoBox = new QGroupBox("Информация об объекте доступа", this);
    QVBoxLayout* infoLayout = new QVBoxLayout(infoBox);
    cardInfoTitle = new QLabel("Выберите событие в таблице выше для просмотра карточки пропуска.", this);
    cardInfoTitle->setTextFormat(Qt::PlainText);
    cardInfoDetails = new QLabel("", this);
    cardInfoDetails->setTextFormat(Qt::PlainText);
    infoLayout->addWidget(cardInfoTitle);
    infoLayout->addWidget(cardInfoDetails);
    passLayout->addWidget(infoBox, 1);

    tabs->addTab(passTab, "Журнал проходов");

    // Вкладка 3 Статистика
    QWidget* statsTab = new QWidget(this);
    QVBoxLayout* statsLayout = new QVBoxLayout(statsTab);

    statsLabel = new QLabel(this);
    statsLabel->setTextFormat(Qt::PlainText);
    statsLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    statsLayout->addWidget(statsLabel);

    QHBoxLayout* exportBar = new QHBoxLayout();
    QPushButton* refreshStatsBtn = new QPushButton("Обновить статистику", this);
    QPushButton* jsonBtn = new QPushButton("Сохранить статистику в JSON", this);
    QPushButton* backupBtn = new QPushButton("Создать резервную копию БД", this);
    QPushButton* logoutBtn = new QPushButton("Выйти из системы", this);
    logoutBtn->setStyleSheet("background-color: #e74c3c; color: white; font-weight: bold;");

    connect(logoutBtn, &QPushButton::clicked, this, &MainWindow::handleLogout);
    connect(refreshStatsBtn, &QPushButton::clicked, this, &MainWindow::refreshStatistics);
    connect(jsonBtn, &QPushButton::clicked, this, &MainWindow::handleExportJson);
    connect(backupBtn, &QPushButton::clicked, this, &MainWindow::handleCreateBackup);

    exportBar->addWidget(refreshStatsBtn);
    exportBar->addWidget(jsonBtn);
    exportBar->addWidget(backupBtn);
    exportBar->addWidget(logoutBtn);
    statsLayout->addLayout(exportBar);

    tabs->addTab(statsTab, "Статистика и обслуживание");
}

// Обновление таблицы сотрудников
void MainWindow::refreshCardsTable() {
    std::vector<EmployeeCard> cards = db.getAllCards(searchEdit->text().trimmed().toStdString());
    cardsTable->setRowCount(static_cast<int>(cards.size()));

    for (int i = 0; i < static_cast<int>(cards.size()); ++i) {
        const EmployeeCard& c = cards[i];
        cardsTable->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
        cardsTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(c.cardNumber)));
        cardsTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(c.fullName)));
        cardsTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(c.department)));
        cardsTable->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(c.position)));
        cardsTable->setItem(i, 5, new QTableWidgetItem(QString::fromStdString(c.cardType)));
        cardsTable->setItem(i, 6, new QTableWidgetItem(QString::number(c.accessLevel)));
        cardsTable->setItem(i, 7, new QTableWidgetItem(QString::fromStdString(c.issueDate + " — " + c.expiryDate)));
        cardsTable->setItem(i, 8, new QTableWidgetItem(c.status == 1 ? "Активен" : "Заблокирован"));
    }
}

// Добавление/редактирование пропуска
bool MainWindow::openCardDialog(EmployeeCard& card, bool isEditMode) {
    QDialog dlg(this);
    dlg.setWindowTitle(isEditMode ? "Редактирование пропуска" : "Выдача нового пропуска");
    dlg.setMinimumWidth(420);

    QFormLayout* form = new QFormLayout(&dlg);
    QLineEdit* numEdit = new QLineEdit(QString::fromStdString(card.cardNumber), &dlg);
    QLineEdit* nameEdit = new QLineEdit(QString::fromStdString(card.fullName), &dlg);
    QLineEdit* deptEdit = new QLineEdit(QString::fromStdString(card.department), &dlg);
    QLineEdit* posEdit = new QLineEdit(QString::fromStdString(card.position), &dlg);

    QComboBox* typeCombo = new QComboBox(&dlg);
    typeCombo->addItems({"RFID-карта", "Магнитный бейдж", "Биометрия"});
    if (!card.cardType.empty()) typeCombo->setCurrentText(QString::fromStdString(card.cardType));

    QSpinBox* lvlSpin = new QSpinBox(&dlg);
    lvlSpin->setRange(1, 5);
    lvlSpin->setValue(card.accessLevel >= 1 && card.accessLevel <= 5 ? card.accessLevel : 2);
    
    // Календарики дат
    QDateEdit* hireEdit = new QDateEdit(&dlg);
    hireEdit->setDisplayFormat("yyyy-MM-dd");
    hireEdit->setCalendarPopup(true);
    hireEdit->setDate(card.hireDate.empty() ? QDate::currentDate() : QDate::fromString(QString::fromStdString(card.hireDate), "yyyy-MM-dd"));

    QDateEdit* issueEdit = new QDateEdit(&dlg);
    issueEdit->setDisplayFormat("yyyy-MM-dd");
    issueEdit->setCalendarPopup(true);
    issueEdit->setDate(card.issueDate.empty() ? QDate::currentDate() : QDate::fromString(QString::fromStdString(card.issueDate), "yyyy-MM-dd"));

    QDateEdit* expEdit = new QDateEdit(&dlg);
    expEdit->setDisplayFormat("yyyy-MM-dd");
    expEdit->setCalendarPopup(true);
    expEdit->setDate(card.expiryDate.empty() ? QDate(2028, 12, 31) : QDate::fromString(QString::fromStdString(card.expiryDate), "yyyy-MM-dd"));

    form->addRow("Номер пропуска:", numEdit);
    form->addRow("ФИО сотрудника:", nameEdit);
    form->addRow("Отдел:", deptEdit);
    form->addRow("Должность:", posEdit);
    form->addRow("Тип пропуска:", typeCombo);
    form->addRow("Уровень доступа (1-5):", lvlSpin);
    form->addRow("Дата приёма:", hireEdit);
    form->addRow("Дата выдачи:", issueEdit);
    form->addRow("Дата окончания:", expEdit);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);

    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, [&]() {
        QString num = numEdit->text().trimmed();
        QString name = nameEdit->text().trimmed();
        QString dept = deptEdit->text().trimmed();
        QString pos = posEdit->text().trimmed();

        if (num.isEmpty() || name.isEmpty() || dept.isEmpty() || pos.isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка ввода", "Заполните все текстовые поля!");
            return;
        }

        if (hireEdit->date() > issueEdit->date()) {
            QMessageBox::warning(&dlg, "Ошибка дат", "Дата приёма не может быть позже даты выдачи!");
            return;
        }
        if (issueEdit->date() > expEdit->date()) {
            QMessageBox::warning(&dlg, "Ошибка дат", "Дата окончания не может быть раньше даты выдачи!");
            return;
        }

        // Сохранение данных
        card.cardNumber = num.toStdString();
        card.fullName = name.toStdString();
        card.department = dept.toStdString();
        card.position = pos.toStdString();
        card.cardType = typeCombo->currentText().toStdString();
        card.accessLevel = lvlSpin->value();
        card.hireDate = hireEdit->date().toString("yyyy-MM-dd").toStdString();
        card.issueDate = issueEdit->date().toString("yyyy-MM-dd").toStdString();
        card.expiryDate = expEdit->date().toString("yyyy-MM-dd").toStdString();

        dlg.accept();
    });

    if (dlg.exec() != QDialog::Accepted) {
        return false;
    }

    return true;
}

void MainWindow::handleAddCard() {
    EmployeeCard card{};
    if (!openCardDialog(card, false)) return;

    if (db.addEmployeeWithCard(card)) {
        refreshCardsTable();
        refreshEventsAndPoints();
        refreshStatistics();
    } else {
       QString err = QString::fromStdString(db.getLastError());

        if (err.contains("duplicate key") || err.contains("уже существует")) {
            QMessageBox::warning(this, "Дубликат", "Пропуск с таким номером уже существует в базе данных.\nПридумайте другой номер.");
        } else {
            QMessageBox::critical(this, "Ошибка", err);
        }
    }
}

void MainWindow::handleEditCard() {
    int row = cardsTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Выбор записи", "Выберите строку в таблице.");
        return;
    }

    std::string oldNum = cardsTable->item(row, 1)->text().toStdString();
    EmployeeCard card = db.getCardByNumber(oldNum);
    if (card.cardNumber.empty()) {
        QMessageBox::warning(this, "Ошибка", "Пропуск не найден в базе данных.");
        return;
    }

    if (!openCardDialog(card, true)) return;

    if (db.updateCard(oldNum, card)) {
        refreshCardsTable();
        refreshEventsAndPoints();
        refreshStatistics();
    } else {
        QString err = QString::fromStdString(db.getLastError());
        if (err.contains("duplicate key") || err.contains("уже существует")) {
            QMessageBox::warning(this, "Дубликат", "Пропуск с таким номером уже существует.\nВыберите другой номер.");
        } else {
            QMessageBox::critical(this, "Ошибка", QString::fromStdString(db.getLastError()));
        }
    }
}

void MainWindow::handleToggleBlockCard() {
    int row = cardsTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Выбор записи", "Выберите строку в таблице.");
        return;
    }

    std::string cardNum = cardsTable->item(row, 1)->text().toStdString();
    EmployeeCard card = db.getCardByNumber(cardNum);
    if (card.cardNumber.empty()) {
        QMessageBox::warning(this, "Ошибка", "Пропуск не найден в базе данных.");
        return;
    }

    int nextStatus = (card.status == 1) ? 0 : 1;
    if (db.setCardStatus(cardNum, nextStatus)) {
        refreshCardsTable();
        refreshStatistics();
    } else {
        QMessageBox::critical(this, "Ошибка", QString::fromStdString(db.getLastError()));
    }
}

void MainWindow::handleDeleteCard() {
    int row = cardsTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Выбор записи", "Выберите строку в таблице.");
        return;
    }

    std::string cardNum = cardsTable->item(row, 1)->text().toStdString();

    QMessageBox msgBox(this);
    msgBox.setWindowTitle("Подтверждение");
    msgBox.setText("Удалить выбранного сотрудника?");
    msgBox.setIcon(QMessageBox::Question);

    QPushButton* yesButton = msgBox.addButton("Да", QMessageBox::YesRole);
    QPushButton* noButton = msgBox.addButton("Нет", QMessageBox::NoRole);
    msgBox.setDefaultButton(noButton);
    
    msgBox.exec();
    
    if (msgBox.clickedButton() != yesButton) {
        return;
    }

    if (db.deleteEmployeeByCard(cardNum)) {
        refreshCardsTable();
        refreshEventsAndPoints();
        refreshStatistics();
    } else {
        QMessageBox::critical(this, "Ошибка", QString::fromStdString(db.getLastError()));
    }
}

void MainWindow::refreshEventsAndPoints() {
    passCardCombo->clear();
    std::vector<EmployeeCard> cards = db.getAllCards();
    for (size_t i = 0; i < cards.size(); ++i) {
        QString label = QString::fromStdString(cards[i].cardNumber + " — " + cards[i].fullName);
        passCardCombo->addItem(label, QString::fromStdString(cards[i].cardNumber));
    }

    pointCombo->clear();
    std::vector<AccessPoint> points = db.getAccessPoints();
    for (size_t i = 0; i < points.size(); ++i) {
        QString label = QString::fromStdString(points[i].code + " (" + points[i].name + ")");
        pointCombo->addItem(label, QString::fromStdString(points[i].code));
    }

    std::vector<PassEvent> events = db.getRecentPassEvents();
    eventsTable->setRowCount(static_cast<int>(events.size()));
    for (int i = 0; i < static_cast<int>(events.size()); ++i) {
        const PassEvent& ev = events[i];
        eventsTable->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
        eventsTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(ev.eventTime)));
        eventsTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(ev.cardNumber)));
        eventsTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(ev.fullName)));
        eventsTable->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(ev.pointName + " (" + ev.direction + ")")));
        eventsTable->setItem(i, 5, new QTableWidgetItem(QString::fromStdString(ev.statusText)));
    }
}

// Фиксация прохода
void MainWindow::handleRegisterPass() {
    if (passCardCombo->currentIndex() < 0 || pointCombo->currentIndex() < 0) {
        QMessageBox::warning(this, "Нет данных", "Выберите пропуск и точку доступа.");
        return;
    }

    std::string cardNum = passCardCombo->currentData().toString().toStdString();
    std::string pointCode = pointCombo->currentData().toString().toStdString();
    std::string dir = directionCombo->currentText().toStdString();

    std::string result = db.registerPass(cardNum, pointCode, dir);
    if (result.empty()) {
        QMessageBox::critical(this, "Ошибка", QString::fromStdString(db.getLastError()));
        return;
    }

    refreshEventsAndPoints();
    refreshStatistics();
    if (eventsTable->rowCount() > 0) {
        eventsTable->selectRow(0);
    }
}

void MainWindow::handleEventRowSelected() {
    int row = eventsTable->currentRow();
    if (row < 0) return;

    std::string cardNum = eventsTable->item(row, 2)->text().toStdString();
    EmployeeCard c = db.getCardByNumber(cardNum);
    if (c.cardNumber.empty()) return;

    cardInfoTitle->setText(QString::fromStdString(
        "Подразделение: " + c.department + "   |   Пропуск №: " + c.cardNumber +
        "   |   ФИО: " + c.fullName));
    cardInfoDetails->setText(QString::fromStdString(
        "Должность: " + c.position + "   |   Уровень " +
        std::to_string(c.accessLevel) + ": " + c.zoneDescription));
}

void MainWindow::refreshStatistics() {
    SkudStats st = db.getStatistics();
    QString text = QString(
        "Сводная статистика ПО «СКУД-Учёт»\n\n"
        "Активных пропусков: %1  |  Заблокированных: %2\n\n"
        "Уровень 1 (Гостевой): %3 чел.\n"
        "Уровень 2 (Базовый): %4 чел.\n"
        "Уровень 3 (Служебный): %5 чел.\n"
        "Уровень 4 (Режимный): %6 чел.\n"
        "Уровень 5 (Полный): %7 чел.\n\n"
        "Зарегистрировано проходов: %8  |  Отказов в доступе: %9")
        .arg(st.totalActiveCards).arg(st.totalBlockedCards)
        .arg(st.byLevel[0]).arg(st.byLevel[1]).arg(st.byLevel[2]).arg(st.byLevel[3]).arg(st.byLevel[4])
        .arg(st.totalPassGranted).arg(st.totalPassDenied);
    statsLabel->setText(text);
}

void MainWindow::handleExportJson() {
    if (StatsExporter::exportToJson(db, "exports/stats.json")) {
        QMessageBox::information(this, "Экспорт завершён", "Статистика сохранена в файл exports/stats.json");
    } else {
        QMessageBox::critical(this, "Ошибка", "Не удалось сохранить файл exports/stats.json");
    }
}

void MainWindow::handleCreateBackup() {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    bool ok = BackupManager::createSqlBackup(db, "exports/backup_skud.sql");
    QApplication::restoreOverrideCursor();

    if (ok) {
        QMessageBox::information(this, "Резервная копия", "Копия БД сохранена в exports/backup_skud.sql");
    } else {
        QMessageBox::critical(this, "Ошибка", "Ошибка при создании резервной копии через pg_dump.");
    }
}

void MainWindow::handleLogout() {
    // Закрытие главного окна с кодом 100
    close();
    QApplication::exit(100); 
}