#include "MainWindow.h"
#include "BackupManager.h"
#include "Security.h"
#include "StatsExporter.h"
#include <QDateEdit>
#include <QDate>
#include <QApplication>
#include <QColor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTime>
#include <QTimeEdit>
#include <QVBoxLayout>
#include <vector>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QPixmap>


// Проверка ФИО
static bool isValidFullName(const QString& name) {
    QRegularExpression rx("^[А-ЯЁA-Z][а-яёa-z]+(-[А-ЯЁA-Z][а-яёa-z]+)?(\\s+[А-ЯЁA-Z][а-яёa-z]+(-[А-ЯЁA-Z][а-яёa-z]+)?){1,3}$");
    return rx.match(name.trimmed()).hasMatch();
}

// Главное окно
MainWindow::MainWindow(Database& dbRef, QWidget* parent)
    : QMainWindow(parent), db(dbRef) {
    setupUi();
    refreshCardsTable();
    refreshEventsAndPoints();
    refreshPointsAndDepts();
    refreshStatistics();
}

// Установка имени пользователя
void MainWindow::setUser(const QString& user) {
    currentUserName = user;
    setUserRole(currentUserRole);
}

// Установка роли пользователя и разграничение прав в интерфейсе
void MainWindow::setUserRole(const QString& role) {
    currentUserRole = role;
    QString roleRus = (role == "operator") ? "Дежурный оператор" : "Администратор ИБ";
    if (titleLabel) {
        titleLabel->setText("ПО «СКУД-Учёт»: Система контроля и управления доступом   |   " +
                            currentUserName + " (" + roleRus + ")");
    }
    bool isAdmin = (role != "operator");
    if (delBtn) delBtn->setEnabled(isAdmin);
    if (backupBtn) backupBtn->setEnabled(isAdmin);
    if (addPointBtn) addPointBtn->setEnabled(isAdmin);
    if (editPointBtn) editPointBtn->setEnabled(isAdmin);
    if (delPointBtn) delPointBtn->setEnabled(isAdmin);
    if (lockdownBtn) lockdownBtn->setEnabled(isAdmin);
    if (normalModeBtn) normalModeBtn->setEnabled(isAdmin);
    if (applyDeptBtn) applyDeptBtn->setEnabled(isAdmin);
    if (blockDeptBtn) blockDeptBtn->setEnabled(isAdmin);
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

    emergencyBannerLabel = new QLabel(this);
    emergencyBannerLabel->setAlignment(Qt::AlignCenter);
    emergencyBannerLabel->setVisible(false);
    mainLayout->addWidget(emergencyBannerLabel);

    QTabWidget* tabs = new QTabWidget(this);
    tabs->tabBar()->setExpanding(false);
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
    delBtn = new QPushButton("Удалить", this);
    delBtn->setStyleSheet("background-color: #dc2626;");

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
    
    QHBoxLayout* filterBar = new QHBoxLayout();
    onlyIncidentsCheck = new QCheckBox("Показать только инциденты безопасности и отказы", this);
    connect(onlyIncidentsCheck, &QCheckBox::toggled, this, &MainWindow::refreshEventsAndPoints);
    filterBar->addWidget(onlyIncidentsCheck);
    filterBar->addStretch();
    passLayout->addLayout(filterBar);
    
    QHBoxLayout* tablesSplit = new QHBoxLayout();

    QGroupBox* journalBox = new QGroupBox("Журнал событий доступа", this);
    QVBoxLayout* journalBoxLayout = new QVBoxLayout(journalBox);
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
    journalBoxLayout->addWidget(eventsTable);
    tablesSplit->addWidget(journalBox, 3);

    QGroupBox* insideBox = new QGroupBox("Сейчас на объекте (внутри)", this);
    QVBoxLayout* insideBoxLayout = new QVBoxLayout(insideBox);
    insideTable = new QTableWidget(this);
    insideTable->setColumnCount(4);
    insideTable->setHorizontalHeaderLabels({"Пропуск", "ФИО сотрудника", "Отдел", "Вход"});
    insideTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    insideTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    insideTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    insideTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    insideTable->verticalHeader()->setVisible(false);
    insideBoxLayout->addWidget(insideTable);
    tablesSplit->addWidget(insideBox, 2);

    passLayout->addLayout(tablesSplit, 3);

    QGroupBox* infoBox = new QGroupBox("Верификация и информация об объекте доступа", this);
    QHBoxLayout* infoMainLayout = new QHBoxLayout(infoBox);

    cardPhotoLabel = new QLabel("Нет фото", this);
    cardPhotoLabel->setFixedSize(90, 90);
    cardPhotoLabel->setAlignment(Qt::AlignCenter);
    cardPhotoLabel->setStyleSheet("border: 1px solid #94a3b8; border-radius: 6px; background: #f8fafc; color: #64748b;");
    infoMainLayout->addWidget(cardPhotoLabel);

    QVBoxLayout* infoTextLayout = new QVBoxLayout();
    cardInfoTitle = new QLabel("Выберите событие в таблице выше для просмотра карточки пропуска.", this);
    cardInfoTitle->setTextFormat(Qt::PlainText);
    cardInfoDetails = new QLabel("", this);
    cardInfoDetails->setTextFormat(Qt::PlainText);
    infoTextLayout->addWidget(cardInfoTitle);
    infoTextLayout->addWidget(cardInfoDetails);
    infoMainLayout->addLayout(infoTextLayout, 1);

    passLayout->addWidget(infoBox, 1);

    tabs->addTab(passTab, "Журнал проходов");

    // Вкладка 3 Точки, группы доступа и ЧС
    QWidget* adminTab = new QWidget(this);
    QVBoxLayout* adminLayout = new QVBoxLayout(adminTab);

    // ЧС
    QGroupBox* emergBox = new QGroupBox("Экстренное управление режимом объекта (ЧС)", this);
    QHBoxLayout* emergLayout = new QHBoxLayout(emergBox);

    QPushButton* evacBtn = new QPushButton("ЭВАКУАЦИЯ (Открыть все точки)", this);
    evacBtn->setStyleSheet("background-color: #d97706; color: white; font-weight: bold; padding: 10px;");
    connect(evacBtn, &QPushButton::clicked, this, &MainWindow::handleEmergencyEvac);

    lockdownBtn = new QPushButton("ЛОКДАУН / ТРЕВОГА (Закрыть всё)", this);
    lockdownBtn->setStyleSheet("background-color: #dc2626; color: white; font-weight: bold; padding: 10px;");
    connect(lockdownBtn, &QPushButton::clicked, this, &MainWindow::handleEmergencyLockdown);

    normalModeBtn = new QPushButton("Вернуть штатный режим", this);
    normalModeBtn->setStyleSheet("background-color: #005A32; color: white; font-weight: bold; padding: 10px;");
    connect(normalModeBtn, &QPushButton::clicked, this, &MainWindow::handleEmergencyNormal);

    emergLayout->addWidget(evacBtn);
    emergLayout->addWidget(lockdownBtn);
    emergLayout->addWidget(normalModeBtn);
    adminLayout->addWidget(emergBox);

    // Нижняя часть слева управление точками, справа групповой доступ для отделов
    QHBoxLayout* adminSplit = new QHBoxLayout();

    // Левый блок точки доступа
    QGroupBox* pointsBox = new QGroupBox("Управление точками доступа (турникеты и считыватели)", this);
    QVBoxLayout* pointsBoxLayout = new QVBoxLayout(pointsBox);

    QHBoxLayout* ptBtnsLayout = new QHBoxLayout();
    addPointBtn = new QPushButton("Добавить точку", this);
    editPointBtn = new QPushButton("Изменить точку", this);
    delPointBtn = new QPushButton("Удалить точку", this);
    delPointBtn->setStyleSheet("background-color: #dc2626;");

    connect(addPointBtn, &QPushButton::clicked, this, &MainWindow::handleAddPoint);
    connect(editPointBtn, &QPushButton::clicked, this, &MainWindow::handleEditPoint);
    connect(delPointBtn, &QPushButton::clicked, this, &MainWindow::handleDeletePoint);

    ptBtnsLayout->addWidget(addPointBtn);
    ptBtnsLayout->addWidget(editPointBtn);
    ptBtnsLayout->addWidget(delPointBtn);
    pointsBoxLayout->addLayout(ptBtnsLayout);

    pointsTable = new QTableWidget(this);
    pointsTable->setColumnCount(6);
    pointsTable->setHorizontalHeaderLabels({"Код", "Название точки", "Зона", "Уровень", "Открытие", "Закрытие"});
    pointsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    pointsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    pointsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    pointsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    pointsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    pointsTable->verticalHeader()->setVisible(false);
    pointsBoxLayout->addWidget(pointsTable);

    adminSplit->addWidget(pointsBox, 3);

    // Правый блок Групповой доступ по отделам
    QGroupBox* deptGroupBox = new QGroupBox("Групповое управление доступом отдела", this);
    QVBoxLayout* deptGroupLayout = new QVBoxLayout(deptGroupBox);

    QLabel* deptHint = new QLabel(
        "Выберите подразделение, чтобы массово назначить уровень допуска всем сотрудникам отдела "
        "или экстренно заблокировать пропуска группы.", this);
    deptHint->setWordWrap(true);
    deptGroupLayout->addWidget(deptHint);

    QFormLayout* deptForm = new QFormLayout();
    deptSelectCombo = new QComboBox(this);
    deptLevelSpin = new QSpinBox(this);
    deptLevelSpin->setRange(1, 5);
    deptLevelSpin->setValue(2);

    deptForm->addRow("Подразделение (отдел):", deptSelectCombo);
    deptForm->addRow("Новый уровень доступа (1-5):", deptLevelSpin);
    deptGroupLayout->addLayout(deptForm);

    applyDeptBtn = new QPushButton("Назначить уровень всему отделу", this);
    connect(applyDeptBtn, &QPushButton::clicked, this, &MainWindow::handleApplyDeptAccess);
    deptGroupLayout->addWidget(applyDeptBtn);

    blockDeptBtn = new QPushButton("Заблокировать все пропуска отдела", this);
    blockDeptBtn->setStyleSheet("background-color: #dc2626;");
    connect(blockDeptBtn, &QPushButton::clicked, this, &MainWindow::handleBlockDeptAccess);
    deptGroupLayout->addWidget(blockDeptBtn);

    deptGroupLayout->addStretch();
    adminSplit->addWidget(deptGroupBox, 2);

    adminLayout->addLayout(adminSplit);
    tabs->addTab(adminTab, "Точки и группы доступа");

    // Вкладка 4 Статистика
    QWidget* statsTab = new QWidget(this);
    QVBoxLayout* statsLayout = new QVBoxLayout(statsTab);

    statsLabel = new QLabel(this);
    statsLabel->setTextFormat(Qt::PlainText);
    statsLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    statsLabel->setStyleSheet("font-size: 14px; padding: 12px;");
    statsLayout->addWidget(statsLabel);

    QGroupBox* wtBox = new QGroupBox("Учёт рабочего времени сотрудников (за текущую смену)", this);
    QVBoxLayout* wtLayout = new QVBoxLayout(wtBox);
    workTimeTable = new QTableWidget(this);
    workTimeTable->setColumnCount(6);
    workTimeTable->setHorizontalHeaderLabels({"Пропуск", "ФИО сотрудника", "Отдел", "Первый вход", "Последний выход", "Отработано"});
    workTimeTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    workTimeTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    workTimeTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    workTimeTable->verticalHeader()->setVisible(false);
    wtLayout->addWidget(workTimeTable);
    statsLayout->addWidget(wtBox, 1);


    QHBoxLayout* exportBar = new QHBoxLayout();
    QPushButton* refreshStatsBtn = new QPushButton("Обновить статистику", this);
    QPushButton* jsonBtn = new QPushButton("Сохранить статистику в JSON", this);
    backupBtn = new QPushButton("Создать резервную копию БД", this);
    QPushButton* logoutBtn = new QPushButton("Выйти из системы", this);
    logoutBtn->setStyleSheet("background-color: #dc2626; color: white; font-weight: bold;");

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
        
        QTableWidgetItem* statusItem = new QTableWidgetItem(c.status == 1 ? "Активен" : "Заблокирован");
        statusItem->setBackground(c.status == 1 ? QColor(220, 252, 231) : QColor(254, 226, 226));
        cardsTable->setItem(i, 8, statusItem);
    }
}

// Добавление/редактирование пропуска
bool MainWindow::openCardDialog(EmployeeCard& card, bool isEditMode) {
    QDialog dlg(this);
    dlg.setWindowTitle(isEditMode ? "Редактирование пропуска" : "Выдача нового пропуска");
    dlg.setMinimumWidth(440);

    QFormLayout* form = new QFormLayout(&dlg);
    QLineEdit* numEdit = new QLineEdit(QString::fromStdString(card.cardNumber), &dlg);
    numEdit->setPlaceholderText("Например: CARD-101");
    QLineEdit* nameEdit = new QLineEdit(QString::fromStdString(card.fullName), &dlg);
    nameEdit->setPlaceholderText("Например: Смирнов Алексей Петрович");
    QLineEdit* deptEdit = new QLineEdit(QString::fromStdString(card.department), &dlg);
    deptEdit->setPlaceholderText("Например: Отдел разработки");
    QLineEdit* posEdit = new QLineEdit(QString::fromStdString(card.position), &dlg);
    posEdit->setPlaceholderText("Например: Ведущий инженер");

    // Валидация ввода полей пропуска
    numEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[A-Za-z0-9-]{1,16}$"), &dlg));
    nameEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁёA-Za-z\\s-]+$"), &dlg));
    deptEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁёA-Za-z0-9\\s.,№-]+$"), &dlg));
    posEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁёA-Za-z0-9\\s.,№-]+$"), &dlg));

    QComboBox* typeCombo = new QComboBox(&dlg);
    typeCombo->addItems({"RFID-карта", "Магнитный бейдж", "Биометрия"});
    if (!card.cardType.empty()) typeCombo->setCurrentText(QString::fromStdString(card.cardType));

    // Выбор и превью фотографии
    QString selectedPhotoPath = QString::fromStdString(card.photoPath);
    QHBoxLayout* photoRowLayout = new QHBoxLayout();
    QLabel* photoPreview = new QLabel(&dlg);
    photoPreview->setFixedSize(72, 72);
    photoPreview->setAlignment(Qt::AlignCenter);
    photoPreview->setStyleSheet("border: 1px solid #94a3b8; border-radius: 4px; background: #f8fafc; color: #64748b;");
    if (!selectedPhotoPath.isEmpty() && QFile::exists(selectedPhotoPath)) {
        photoPreview->setPixmap(QPixmap(selectedPhotoPath).scaled(70, 70, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
        photoPreview->setText("Нет фото");
    }

    QPushButton* uploadPhotoBtn = new QPushButton("Загрузить фото...", &dlg);
    photoRowLayout->addWidget(photoPreview);
    photoRowLayout->addWidget(uploadPhotoBtn);

    QObject::connect(uploadPhotoBtn, &QPushButton::clicked, [&]() {
        QString filePath = QFileDialog::getOpenFileName(&dlg, "Выберите фото сотрудника", "", "Изображения (*.png *.jpg *.jpeg *.bmp)");
        if (!filePath.isEmpty()) {
            selectedPhotoPath = filePath;
            photoPreview->setPixmap(QPixmap(filePath).scaled(70, 70, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
    });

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
    form->addRow("Фото:", photoRowLayout);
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
        if (num.size() < 2) {
            QMessageBox::warning(&dlg, "Ошибка ввода", "Номер пропуска должен содержать минимум 2 символа.");
            numEdit->setFocus();
            return;
        }
        if (!isValidFullName(name)) {
            QMessageBox::warning(&dlg, "Ошибка в ФИО",
                "Введите корректные Фамилию и Имя (минимум 2 слова с заглавной буквы, только буквы и дефис).\nПример: Смирнов Алексей Петрович");
            nameEdit->setFocus();
            return;
        }
        if (dept.size() < 2 || pos.size() < 2) {
            QMessageBox::warning(&dlg, "Ошибка ввода", "Название отдела и должности должно содержать минимум 2 символа.");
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

        if (typeCombo->currentText() == "Биометрия" && (selectedPhotoPath.isEmpty() || !QFile::exists(selectedPhotoPath))) {
            QMessageBox::warning(&dlg, "Биометрия", "Для биометрического пропуска необходимо загрузить фотографию сотрудника");
            return;
        }

        if (!selectedPhotoPath.isEmpty() && QFile::exists(selectedPhotoPath)) {
            QDir().mkpath("photos");
            QString ext = QFileInfo(selectedPhotoPath).suffix();
            if (ext.isEmpty()) ext = "png";
            QString destPath = "photos/" + num.toUpper() + "." + ext;
            if (QFileInfo(selectedPhotoPath).absoluteFilePath() != QFileInfo(destPath).absoluteFilePath()) {
                QFile::remove(destPath);
                QFile::copy(selectedPhotoPath, destPath);
            }
            card.photoPath = destPath.toStdString();
        } else {
            card.photoPath.clear();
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
        refreshPointsAndDepts();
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
        refreshPointsAndDepts();
        refreshStatistics();
    } else {
        QString err = QString::fromStdString(db.getLastError());
        if (err.contains("duplicate key") || err.contains("уже существует")) {
            QMessageBox::warning(this, "Дубликат", "Пропуск с таким номером уже существует.\nВыберите другой номер.");
        } else {
            QMessageBox::critical(this, "Ошибка", err);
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
        db.logSecurityAudit("AUDIT_BLOCK", cardNum);
        refreshCardsTable();
        refreshEventsAndPoints();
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
        refreshPointsAndDepts();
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
        QString label = QString::fromStdString(points[i].code + " (" + points[i].name + " [ур. " + std::to_string(points[i].requiredLevel) + "])");
        pointCombo->addItem(label, QString::fromStdString(points[i].code));
    }

    std::vector<PassEvent> allEvents = db.getRecentPassEvents();
    std::vector<PassEvent> events;
    bool onlyIncidents = (onlyIncidentsCheck && onlyIncidentsCheck->isChecked());

    for (size_t i = 0; i < allEvents.size(); ++i) {
        if (!onlyIncidents || allEvents[i].statusText != "Проход разрешён") {
            events.push_back(allEvents[i]);
        }
    }
    eventsTable->setRowCount(static_cast<int>(events.size()));
    for (int i = 0; i < static_cast<int>(events.size()); ++i) {
        const PassEvent& ev = events[i];
        bool isGranted = (ev.statusText == "Проход разрешён");
        QColor rowBg = isGranted ? QColor(220, 252, 231) : QColor(254, 226, 226);
        eventsTable->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
        eventsTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(ev.eventTime)));
        eventsTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(ev.cardNumber)));
        eventsTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(ev.fullName)));
        eventsTable->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(ev.pointName + " (" + ev.direction + ")")));
        QTableWidgetItem* stItem = new QTableWidgetItem(QString::fromStdString(ev.statusText));
        stItem->setBackground(rowBg);
        eventsTable->setItem(i, 5, stItem);
    }
    refreshInsideTable();
}

void MainWindow::refreshInsideTable() {
    if (!insideTable) return;
    std::vector<PersonInside> inside = db.getEmployeesInside();
    insideTable->setRowCount(static_cast<int>(inside.size()));
    for (int i = 0; i < static_cast<int>(inside.size()); ++i) {
        insideTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(inside[i].cardNumber)));
        insideTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(inside[i].fullName)));
        insideTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(inside[i].department)));
        insideTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(inside[i].entryTime)));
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

    if (cardPhotoLabel) {
        if (!c.photoPath.empty() && QFile::exists(QString::fromStdString(c.photoPath))) {
            cardPhotoLabel->setPixmap(QPixmap(QString::fromStdString(c.photoPath)).scaled(86, 86, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        } else {
            cardPhotoLabel->clear();
            cardPhotoLabel->setText("Нет фото");
        }
    }
}


void MainWindow::refreshPointsAndDepts() {
    if (pointsTable) {
        std::vector<AccessPoint> points = db.getAccessPoints();
        pointsTable->setRowCount(static_cast<int>(points.size()));
        for (int i = 0; i < static_cast<int>(points.size()); ++i) {
            pointsTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(points[i].code)));
            pointsTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(points[i].name)));
            pointsTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(points[i].zone)));
            pointsTable->setItem(i, 3, new QTableWidgetItem(QString::number(points[i].requiredLevel)));
            pointsTable->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(points[i].openTime)));
            pointsTable->setItem(i, 5, new QTableWidgetItem(QString::fromStdString(points[i].closeTime)));
        }
    }
    if (deptSelectCombo) {
        QString prev = deptSelectCombo->currentText();
        deptSelectCombo->clear();
        std::vector<std::string> depts = db.getAllDepartments();
        for (size_t i = 0; i < depts.size(); ++i) {
            deptSelectCombo->addItem(QString::fromStdString(depts[i]));
        }
        int idx = deptSelectCombo->findText(prev);
        if (idx >= 0) deptSelectCombo->setCurrentIndex(idx);
    }
}

bool MainWindow::openPointDialog(AccessPoint& point, bool isEditMode) {
    QDialog dlg(this);
    dlg.setWindowTitle(isEditMode ? "Редактирование точки доступа" : "Новая точка доступа");
    dlg.setMinimumWidth(420);
    QFormLayout* form = new QFormLayout(&dlg);

    QLineEdit* codeEdit = new QLineEdit(QString::fromStdString(point.code), &dlg);
    codeEdit->setPlaceholderText("Например: TD-4");
    codeEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[A-Za-z0-9-]{1,16}$"), &dlg));

    QLineEdit* nameEdit = new QLineEdit(QString::fromStdString(point.name), &dlg);
    nameEdit->setPlaceholderText("Например: Турникет №2 (Корпус Б)");
    nameEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁёA-Za-z0-9\\s.,№()-]+$"), &dlg));

    QLineEdit* zoneEdit = new QLineEdit(QString::fromStdString(point.zone), &dlg);
    zoneEdit->setPlaceholderText("Например: Учебный корпус");
    zoneEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("^[А-Яа-яЁёA-Za-z0-9\\s.,№()-]+$"), &dlg));

    QSpinBox* lvlSpin = new QSpinBox(&dlg);
    lvlSpin->setRange(1, 5);
    lvlSpin->setValue(point.requiredLevel >= 1 && point.requiredLevel <= 5 ? point.requiredLevel : 2);

    QTimeEdit* openTimeEdit = new QTimeEdit(&dlg);
    openTimeEdit->setDisplayFormat("HH:mm:ss");
    openTimeEdit->setTime(point.openTime.empty() ? QTime(6, 0, 0) : QTime::fromString(QString::fromStdString(point.openTime), "HH:mm:ss"));

    QTimeEdit* closeTimeEdit = new QTimeEdit(&dlg);
    closeTimeEdit->setDisplayFormat("HH:mm:ss");
    closeTimeEdit->setTime(point.closeTime.empty() ? QTime(23, 0, 0) : QTime::fromString(QString::fromStdString(point.closeTime), "HH:mm:ss"));

    form->addRow("Код точки (ID):", codeEdit);
    form->addRow("Название точки:", nameEdit);
    form->addRow("Зона контроля:", zoneEdit);
    form->addRow("Требуемый уровень (1-5):", lvlSpin);
    form->addRow("Время открытия:", openTimeEdit);
    form->addRow("Время закрытия:", closeTimeEdit);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);

    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, [&]() {
        QString c = codeEdit->text().trimmed();
        QString n = nameEdit->text().trimmed();
        QString z = zoneEdit->text().trimmed();

        if (c.size() < 2 || n.size() < 3 || z.size() < 3) {
            QMessageBox::warning(&dlg, "Ошибка ввода", "Заполните корректно код (мин. 2 симв.), название и зону точки доступа.");
            return;
        }
        if (openTimeEdit->time() >= closeTimeEdit->time()) {
            QMessageBox::warning(&dlg, "Ошибка времени", "Время открытия должно быть меньше времени закрытия!");
            return;
        }

        point.code = c.toStdString();
        point.name = n.toStdString();
        point.zone = z.toStdString();
        point.requiredLevel = lvlSpin->value();
        point.openTime = openTimeEdit->time().toString("HH:mm:ss").toStdString();
        point.closeTime = closeTimeEdit->time().toString("HH:mm:ss").toStdString();

        dlg.accept();
    });

    return dlg.exec() == QDialog::Accepted;
}

void MainWindow::handleAddPoint() {
    AccessPoint pt{};
    if (!openPointDialog(pt, false)) return;
    if (db.addAccessPoint(pt)) {
        refreshPointsAndDepts();
        refreshEventsAndPoints();
    } else {
        QMessageBox::warning(this, "Ошибка", QString::fromStdString(db.getLastError()));
    }
}

void MainWindow::handleEditPoint() {
    int row = pointsTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Выбор точки", "Выберите точку доступа в таблице.");
        return;
    }

    std::string oldCode = pointsTable->item(row, 0)->text().toStdString();
    AccessPoint pt{};
    pt.code = oldCode;
    pt.name = pointsTable->item(row, 1)->text().toStdString();
    pt.zone = pointsTable->item(row, 2)->text().toStdString();
    pt.requiredLevel = pointsTable->item(row, 3)->text().toInt();
    pt.openTime = pointsTable->item(row, 4)->text().toStdString();
    pt.closeTime = pointsTable->item(row, 5)->text().toStdString();

    if (!openPointDialog(pt, true)) return;
    if (db.updateAccessPoint(oldCode, pt)) {
        refreshPointsAndDepts();
        refreshEventsAndPoints();
    } else {
        QMessageBox::warning(this, "Ошибка", QString::fromStdString(db.getLastError()));
    }
}

void MainWindow::handleDeletePoint() {
    int row = pointsTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Выбор точки", "Выберите точку доступа в таблице.");
        return;
    }

    std::string code = pointsTable->item(row, 0)->text().toStdString();
    if (db.deleteAccessPoint(code)) {
        refreshPointsAndDepts();
        refreshEventsAndPoints();
    } else {
        QMessageBox::warning(this, "Ошибка удаления", QString::fromStdString(db.getLastError()));
    }
}

void MainWindow::handleApplyDeptAccess() {
    if (deptSelectCombo->currentIndex() < 0) {
        QMessageBox::information(this, "Нет отдела", "Сначала добавьте сотрудников с указанием отдела.");
        return;
    }

    std::string dept = deptSelectCombo->currentText().toStdString();
    int newLvl = deptLevelSpin->value();

    if (db.updateDepartmentAccess(dept, newLvl, 1)) {
        db.logSecurityAudit("AUDIT_DEPT", dept);
        refreshCardsTable();
        refreshEventsAndPoints();
        refreshStatistics();
        QMessageBox::information(this, "Групповой доступ обновлён",
            QString("Для всех сотрудников отдела «%1» установлен уровень доступа %2.")
                .arg(QString::fromStdString(dept)).arg(newLvl));
    } else {
        QMessageBox::warning(this, "Ошибка", QString::fromStdString(db.getLastError()));
    }
}

void MainWindow::handleBlockDeptAccess() {
    if (deptSelectCombo->currentIndex() < 0) {
        QMessageBox::information(this, "Нет отдела", "Выберите отдел.");
        return;
    }

    std::string dept = deptSelectCombo->currentText().toStdString();
    if (db.updateDepartmentAccess(dept, -1, 0)) {
        db.logSecurityAudit("AUDIT_DEPT_BLK", dept);
        refreshCardsTable();
        refreshEventsAndPoints();
        refreshStatistics();
        QMessageBox::warning(this, "Отдел заблокирован",
            QString("Все пропуска сотрудников отдела «%1» заблокированы.")
                .arg(QString::fromStdString(dept)));
    } else {
        QMessageBox::warning(this, "Ошибка", QString::fromStdString(db.getLastError()));
    }
}

void MainWindow::handleEmergencyEvac() {
    if (db.setEmergencyMode(1)) {
        db.logSecurityAudit("AUDIT_EMERG", "EVAC");
        emergencyBannerLabel->setText("Внимание! Включён режим эвакуации — все точки доступа открыты!");
        emergencyBannerLabel->setStyleSheet("background-color: #f59e0b; color: #000000; font-weight: bold; font-size: 14px; padding: 8px; border-radius: 4px;");
        emergencyBannerLabel->setVisible(true);
        refreshPointsAndDepts();
        refreshEventsAndPoints();
    }
}

void MainWindow::handleEmergencyLockdown() {
    if (db.setEmergencyMode(2)) {
        db.logSecurityAudit("AUDIT_EMERG", "LOCKDOWN");
        emergencyBannerLabel->setText("Внимание! Включён режим локдауна — доступ разрешён только службе безопасности (уровень 5)!");
        emergencyBannerLabel->setStyleSheet("background-color: #dc2626; color: #ffffff; font-weight: bold; font-size: 14px; padding: 8px; border-radius: 4px;");
        emergencyBannerLabel->setVisible(true);
        refreshPointsAndDepts();
        refreshEventsAndPoints();
    }
}

void MainWindow::handleEmergencyNormal() {
    if (db.setEmergencyMode(0)) {
        emergencyBannerLabel->setVisible(false);
        refreshPointsAndDepts();
        refreshEventsAndPoints();
    }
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

    if (workTimeTable) {
    std::vector<WorkTimeRecord> wt = db.getWorkTimeSummary();
    workTimeTable->setRowCount(static_cast<int>(wt.size()));
    for (int i = 0; i < static_cast<int>(wt.size()); ++i) {
        workTimeTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(wt[i].cardNumber)));
        workTimeTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(wt[i].fullName)));
        workTimeTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(wt[i].department)));
        workTimeTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(wt[i].firstIn)));
        workTimeTable->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(wt[i].lastOut)));
        workTimeTable->setItem(i, 5, new QTableWidgetItem(QString::fromStdString(wt[i].durationStr)));
    }
    }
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
        db.logSecurityAudit("AUDIT_BACKUP", "SQL");
        refreshEventsAndPoints();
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