#ifndef OUTFILEGENERATOR_H
#define OUTFILEGENERATOR_H

#include <QFile>
#include <QString>
#include <QTextStream>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>
#include <QFileInfo>
#include <QDir>
#include <QHash>
#include <QMessageBox>
#include <QFileDialog>
#include <QSettings>
#include "constants.h"

class OutFileGenerator
{
public:
    enum class OutputEncoding {
        Utf8,
        Cp1251
    };

    OutFileGenerator(QWidget* parent);
    bool setGenerationPath();
    QString getLastError();
    QString getCurrentGenFilePath() const { return currentGenFilePath; }
    QString restoreLastGenFilePath();
    bool hasActiveGenFile() const { return !currentGenFilePath.isEmpty(); }
    void setOutputEncoding(OutputEncoding encoding) { outputEncoding = encoding; }
    // Явно задать путь выходного файла (режим командной строки)
    void setGenFilePath(const QString& path) { currentGenFilePath = path; }
    // Сохранять ручную шапку существующего выходного файла: всё от начала файла
    // до строки #include "MBedit.h" включительно переносится в новый файл как есть
    void setKeepHeader(bool keep) { keepHeader = keep; }
    // Предупреждение последней генерации (сама генерация при этом успешна)
    QString getLastWarning() const { return lastWarning; }

    bool generate(const QJsonArray& data, const QJsonArray& baseValues);
private:
    QWidget* parent;
    QString lastError;
    QString lastWarning;
    QString currentGenFilePath;
    OutputEncoding outputEncoding = OutputEncoding::Utf8;
    bool keepHeader = false;
    QString getLastDirectory() const;
    void saveLastDirectory(const QString& path);
    bool readKeptHeader(QByteArray& header);
    bool writeGeneratedText(QFile& file, const QByteArray& rawPrefix, const QString& text);
    QByteArray encodeCp1251(const QString& text) const;

    typedef enum {
        FOR_READ,
        FOR_WRITE,
    } TdirectionType;

    const QHash<QString, QString> TYPE_TO_IQ_FUNC = {
        {"int16",  "Int16toIQ"},
        {"Uint16", "UInt16toIQ"},
    };

    const QHash<QString, QString> IQ_TO_TYPE_FUNC = {
        {"int16",  "IQtoInt16"},
        {"Uint16", "IQtoUInt16"},
    };

    const QHash<QString, QString> TYPE_TO_FLOAT_FUNC = {
        {"int16",  "Int16toFloat"},
        {"Uint16", "UInt16toFloat"},
    };

    const QHash<QString, QString> FLOAT_TO_TYPE_FUNC = {
        {"int16",  "FloattoInt16"},
        {"Uint16", "FloattoUInt16"},
    };

    const QString IS_DRV_IN_STOP = "MBEDIT_IS_DRV_IN_STOP()"; //Макрос проверки состояния СУ

    QString funcHandlerGen(const QString& funcName, const QStringList& targetAccessTypes, const QJsonArray& data, const QJsonArray& baseValues, TdirectionType readOrWrite);
    QString funcHandlerGen_R(const QString& funcName, const QJsonObject& obj, const QString& IQformat, const QString& baseValue);
    QString funcHandlerGen_W(const QString& funcName, const QJsonObject& obj, const QString& IQformat, const QString& baseValue);
    QString arrayGen(const QString& arrName, const QStringList& targetAccessTypes, const QJsonArray& data);
    void setError(const QString& message);
    QString IQformatToBaseQ(const QString& str);
    QString IQformatToIQNumber(const QString& str);
};

#endif // OUTFILEGENERATOR_H
