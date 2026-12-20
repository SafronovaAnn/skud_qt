#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include "Database.h"
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>

// Главное окно приложения
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(Database& dbRef, QWidget* parent = nullptr);

    void setUser(const QString& user);
    void setUserRole(const QString& role);

private slots:
    void refreshCardsTable();
    void handleAddCard();
    void handleEditCard();
    void handleToggleBlockCard();
    void handleDeleteCard();
    void handleLogout();

    void refreshEventsAndPoints();
    void handleRegisterPass();
    void handleEventRowSelected();
    void refreshInsideTable(); 

    void refreshPointsAndDepts();
    void handleAddPoint();
    void handleEditPoint();
    void handleDeletePoint();
    void handleApplyDeptAccess();
    void handleBlockDeptAccess();
    void handleEmergencyNormal();
    void handleEmergencyEvac();
    void handleEmergencyLockdown();

    void refreshStatistics();
    void handleExportJson();
    void handleCreateBackup();

private:
    Database& db;
    QString currentUserName = "admin";
    QString currentUserRole = "admin";

    // Заголовок окна и баннер ЧС
    QLabel* titleLabel;
    QLabel* emergencyBannerLabel;

    // Элементы вкладки "Сотрудники"
    QLineEdit* searchEdit;
    QTimer* searchTimer;
    QTableWidget* cardsTable;
    QPushButton* delBtn;

    // Элементы вкладки "Журнал проходов"
    QComboBox* passCardCombo;
    QComboBox* pointCombo;
    QComboBox* directionCombo;
    QCheckBox* onlyIncidentsCheck;
    QTableWidget* eventsTable;
    QTableWidget* insideTable;
    QLabel* cardInfoTitle;

    QLabel* cardPhotoLabel;
    QLabel* cardInfoDetails;

    // Элементы вкладки "Точки и группы доступа"
    QTableWidget* pointsTable;
    QPushButton* addPointBtn;
    QPushButton* editPointBtn;
    QPushButton* delPointBtn;
    QPushButton* lockdownBtn;
    QPushButton* normalModeBtn;
    QComboBox* deptSelectCombo;
    QSpinBox* deptLevelSpin;
    QPushButton* applyDeptBtn;
    QPushButton* blockDeptBtn;

    // Элементы вкладки "Статистика"
    QLabel* statsLabel;
    QPushButton* backupBtn;

    QTableWidget* workTimeTable;
    
    void setupUi(); // Создание интерфейса
    bool openCardDialog(EmployeeCard& card, bool isEditMode); // Добавление/редактирование пропуска
    bool openPointDialog(AccessPoint& point, bool isEditMode); // Добавление/редактирование точки
};

#endif