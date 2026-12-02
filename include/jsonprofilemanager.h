#ifndef JSONPROFILEMANAGER_H
#define JSONPROFILEMANAGER_H

#include <QString>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QWidget>
#include <optional>
#include <QFile>
#include <QDir>
#include <QSettings>
#include <QFileDialog>
#include <QTableWidgetItem>
#include <QTableWidget>
#include <QWidget>
#include "constants.h"

class JsonProfileManager
{
public:
    explicit JsonProfileManager(QWidget* parent);

    typedef struct {
        QJsonArray  data;
        QJsonArray  baseValues;
    } TProfileResult;

    // Основные операции с профилями
    // rememberDirectory = false - не запоминать директорию в настройках (режим командной строки)
    std::optional<TProfileResult> readProfileFormPath(const QString& profilePath, bool rememberDirectory = true); // загрузка
    std::optional<TProfileResult> readProfile() {return readProfileFormPath(currentProfilePath);}; // загрузка
    bool saveProfile(QTableWidget* tableData, QTableWidget* tableBaseValues);   // Сохранить в текущий файл
    bool saveProfileAs(QTableWidget* tableData, QTableWidget* tableBaseValues); // Сохранить как...
    QString getLastDirectory() const;
    void setProfilePath(const QString& path) {currentProfilePath = path;};
    QStringList getRecentProfiles() const;
    void addRecentProfile(const QString& path);
    void removeRecentProfile(const QString& path);

    // Валидация
    bool validateProfile(const QJsonArray& data);

    // Таблица -> массив JSON в формате профиля (используется и для экспорта в Excel)
    QJsonArray tableToJsonArray(QTableWidget* table, const QStringList&, const QStringList& = {});

    // Геттеры
    QString getCurrentProfilePath() const { return currentProfilePath; }
    QString getLastError() const { return lastError; }
    bool hasActiveProfile() const { return !currentProfilePath.isEmpty(); }

    //Ключи json файла
    //Ключи параметров, которые соотвествуют колонкам таблицы
    const QStringList DATA_MAIN_KEYS = Constants::JsonKeys::Data::MAIN_KEYS();

    //Ключи параметров, которые есть у строки, но в таблице не отображены
    const QStringList DATA_HIDDEN_KEYS = Constants::JsonKeys::Data::HIDDEN_KEYS();

    const QStringList BASE_VALUES_ARR_KEYS = Constants::JsonKeys::BaseValues::KEYS();

private:
    QWidget* parent;
    QString  currentProfilePath;
    QString  lastError;

    // Внутренние методы
    bool writeJsonFile(const QString& filePath, const QJsonArray& data);
    void setError(const QString& error) { lastError = error; }
    std::optional<QJsonObject> readJsonObj(const QString& filePath);
    std::optional<QJsonArray> readJsonArr(const QString& filePath, const QString& field);


    // Работа с настройками
    void saveLastDirectory(const QString& path);
};

#endif // JSONPROFILEMANAGER_H
