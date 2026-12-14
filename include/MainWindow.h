#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include "Database.h"
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>

// Главное окно приложения
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(Database& dbRef, QWidget* parent = nullptr);

    // Установка имени текущего пользователя в заголовок
    void setUser(const QString& user) {
        if (titleLabel) {
            titleLabel->setText("ПО «СКУД-Учёт»: Система контроля и управления доступом   |   Пользователь: " + user);
        }
    }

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

    void refreshStatistics();
    void handleExportJson();
    void handleCreateBackup();

private:
    Database& db;

    // Элементы вкладки "Сотрудники"
    QLineEdit* searchEdit;
    QTimer* searchTimer;
    QTableWidget* cardsTable;

    // Элементы вкладки "Журнал проходов"
    QComboBox* passCardCombo;
    QComboBox* pointCombo;
    QComboBox* directionCombo;
    QTableWidget* eventsTable;
    QLabel* cardInfoTitle;
    QLabel* cardInfoDetails;

    // Элементы вкладки "Статистика"
    QLabel* statsLabel;

    // Заголовок окна
    QLabel* titleLabel;

    void setupUi(); // Создание интерфейса
    bool openCardDialog(EmployeeCard& card, bool isEditMode); // Добавление/редактирование пропуска
};

#endif