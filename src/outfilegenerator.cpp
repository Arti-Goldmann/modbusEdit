#include "outfilegenerator.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

OutFileGenerator::OutFileGenerator(QWidget* parent) : parent(parent) {}

bool OutFileGenerator::setGenerationPath() {

    QString lastDir = getLastDirectory();
    QString fileGenDir = QFileDialog::getExistingDirectory(
        parent,
        QObject::tr("Выберите директорию"),
        lastDir,
        QFileDialog::ShowDirsOnly
        );

    if (fileGenDir.isEmpty()) {
        // Пользователь отменил выбор - это не ошибка, lastError оставляем пустым
        lastError.clear();
        return false;
    }

    // Нашли директорию
    currentGenFilePath = fileGenDir + "/MBedit.c";
    saveLastDirectory(currentGenFilePath);

    return true;
}

// Ищет в существующем выходном файле ручную шапку: всё от начала файла до строки
// #include "MBedit.h" включительно. Байты шапки сохраняются как есть (кодировку
// не трогаем), только CRLF приводится к LF - при записи в текстовом режиме
// переводы строк снова станут системными.
// Если файла или строки #include нет - header остаётся пустым (будет
// стандартная шапка) и выставляется предупреждение. false - только при ошибке чтения.
bool OutFileGenerator::readKeptHeader(QByteArray& header) {
    header.clear();

    QFile oldFile(currentGenFilePath);
    if (!oldFile.exists()) {
        lastWarning = QString("Файл %1 не существует - записана стандартная шапка").arg(currentGenFilePath);
        return true;
    }
    if (!oldFile.open(QIODevice::ReadOnly)) {
        setError(QString("Не удалось прочитать шапку из файла: %1\nОшибка: %2").arg(currentGenFilePath, oldFile.errorString()));
        return false;
    }
    const QByteArray oldContent = oldFile.readAll();
    oldFile.close();

    const QByteArray includeLine = "#include \"MBedit.h\"";
    const qsizetype includePos = oldContent.indexOf(includeLine);
    if (includePos < 0) {
        lastWarning = QString("В файле %1 нет строки %2 - записана стандартная шапка")
                          .arg(currentGenFilePath, QString::fromLatin1(includeLine));
        return true;
    }

    const qsizetype lineEnd = oldContent.indexOf('\n', includePos);
    header = (lineEnd < 0) ? oldContent + '\n' : oldContent.left(lineEnd + 1);
    header.replace("\r\n", "\n");
    return true;
}

bool OutFileGenerator::generate(const QJsonArray& data, const QJsonArray& baseValues) {
    lastError.clear();
    lastWarning.clear();

    // Шапку старого файла читаем до того, как файл будет перезаписан
    QByteArray keptHeader;
    if (keepHeader && !readKeptHeader(keptHeader)) {
        return false;
    }

    QFile file(currentGenFilePath);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text)){
        setError(QString("Не удалось открыть файл: %1\nОшибка: %2").arg(currentGenFilePath, file.errorString()));
        return false;
    }

    QString output;
    QTextStream out(&output);
    try{
        //TODO: coils и DI тоже сделать
        if (keptHeader.isEmpty()) {
            out << "//The file was generated automatically.\n#include \"MBedit.h\"\n\n"; //Раскоментить чтобы обычные файлы генерировать
        } else {
            out << "\n"; // Шапка (до #include включительно) пишется из старого файла, после неё пустая строка
        }

        //Формируем функцию на чтение для RW (Holding Registers RW)
        out << funcHandlerGen("MBhandlerHR_R", {Constants::AccessType::READ_WRITE, Constants::AccessType::READ_WRITE_IN_STOP, Constants::AccessType::READ_WRITE_READ_ONLY}, data, baseValues, FOR_READ);
        //Формируем функцию на запись для RW (Holding Registers RW)
        out << funcHandlerGen("MBhandlerHR_W", {Constants::AccessType::READ_WRITE, Constants::AccessType::READ_WRITE_IN_STOP, Constants::AccessType::READ_WRITE_READ_ONLY}, data, baseValues, FOR_WRITE);
        //Формируем функцию на чтение для R (Input Registers R)
        out << funcHandlerGen("MBhandlerIR_R", {Constants::AccessType::READ_ONLY}, data, baseValues, FOR_READ);

        out << "// R/W-variables.\n";
        out << arrayGen("mbodHR", {Constants::AccessType::READ_WRITE, Constants::AccessType::READ_WRITE_IN_STOP, Constants::AccessType::READ_WRITE_READ_ONLY}, data);
        out << arrayGen("mbodIR", {Constants::AccessType::READ_ONLY}, data);

        //TODO: coils и DI тоже сделать
        out << "TModbusSlaveDictObj mbodC[] =\n";
        out << "{\n";
        out << "    0, 0xFFFF   // конец\n";
        out << "};\n";
        out << "\n";
        out << "TModbusSlaveDictObj mbodDI[] =\n";
        out << "{\n";
        out << "    0, 0xFFFF   // конец\n";
        out << "};\n";
        out << "\n";

        if (!writeGeneratedText(file, keptHeader, output)) {
            file.close();
            return false;
        }

        file.close();
    } catch (const std::exception& e) {
        setError(QString("Ошибка при генерации: %1").arg(e.what()));
        file.close();
        return false;
    }
    return true;
}

bool OutFileGenerator::writeGeneratedText(QFile& file, const QByteArray& rawPrefix, const QString& text) {
    // rawPrefix - уже готовые байты (сохранённая шапка), их не перекодируем
    QByteArray encodedText = rawPrefix;

    if (outputEncoding == OutputEncoding::Utf8) {
        // UTF-8 оставляем кодировкой по умолчанию для совместимости с текущим поведением программы.
        encodedText += text.toUtf8();
    } else {
        // CP1251 кодируем сами: в Qt 6 именованный кодировщик windows-1251
        // может быть недоступен в конкретной сборке Qt.
        encodedText += encodeCp1251(text);
    }

    qint64 bytesWritten = file.write(encodedText);
    if (bytesWritten == -1) {
        setError(QString("Не удалось записать в файл: %1\nОшибка: %2").arg(currentGenFilePath, file.errorString()));
        return false;
    }
    if (bytesWritten != encodedText.size()) {
        setError(QString("В файл записались не все данные: %1\nОшибка: %2").arg(currentGenFilePath, file.errorString()));
        return false;
    }

    return true;
}

QByteArray OutFileGenerator::encodeCp1251(const QString& text) const {
#ifdef Q_OS_WIN
    // QString хранит текст как UTF-16, а Windows умеет напрямую конвертировать
    // UTF-16 в нужную однобайтовую кодировку. Так мы не зависим от наличия
    // QTextCodec/QStringEncoder и не поддерживаем таблицу CP1251 вручную.
    constexpr UINT cp1251 = 1251;
    const auto* wideText = reinterpret_cast<const wchar_t*>(text.utf16());
    const int wideLength = text.size();

    int byteLength = WideCharToMultiByte(
        cp1251,
        0,
        wideText,
        wideLength,
        nullptr,
        0,
        nullptr,
        nullptr);

    if (byteLength <= 0) {
        return {};
    }

    QByteArray result(byteLength, Qt::Uninitialized);
    WideCharToMultiByte(
        cp1251,
        0,
        wideText,
        wideLength,
        result.data(),
        byteLength,
        nullptr,
        nullptr);

    return result;
#else
    // Сейчас приложение собирается под Windows. Если понадобится другая ОС,
    // для CP1251 лучше добавить отдельную реализацию или вернуть ошибку выше.
    return text.toUtf8();
#endif
}

QString OutFileGenerator::funcHandlerGen(const QString& funcName, const QStringList& targetAccessTypes, const QJsonArray& data, const QJsonArray& baseValues, TdirectionType readOrWrite) {
    QString output;

    //Начало функции
    output.append("void " + funcName + "(TModbusSlaveDictObj* reg, Uint16 callbackTag)\n{\n\tswitch (reg->mbIndex)\n\t{\n");

    for(const QJsonValue &val : std::as_const(data)) {

        QJsonObject obj = val.toObject();
        QString paramType = obj[Constants::JsonKeys::Data::PARAM_TYPE].toString();
        if (paramType != Constants::ParamType::COMMON && paramType != Constants::ParamType::USER) {
            continue;
        }

        QString accessType = obj[Constants::JsonKeys::Data::ACCESS_TYPE].toString();

        if(targetAccessTypes.contains(accessType)) { //Нашли объект с нужным типом доступа
            QString baseValue;
            QString IQformat;

            //Ищем base значение для этой data
            for(const QJsonValue &baseVal : std::as_const(baseValues)) {
                QJsonObject baseObj = baseVal.toObject();

                if(obj[Constants::JsonKeys::Data::BASE] == baseObj[Constants::JsonKeys::BaseValues::BASE_NAME]) { //Имена базовой величины совпали
                    baseValue = baseObj[Constants::JsonKeys::BaseValues::BASE_VALUE].toString();
                    IQformat = baseObj[Constants::JsonKeys::BaseValues::IQ_FORMAT].toString();
                }
            }

            //Начало switch case
            output.append(QString("\t\tcase %1:\n").arg(obj[Constants::JsonKeys::Data::ADDRESS_DEC].toString().toInt())); //Пишем case и адрес регистра
            output.append("\t\t{\n");

            //Если только в стопе, и формируем код на запись, то добавляем проверку состояние в стопе ли СУ
            if(accessType == Constants::AccessType::READ_WRITE_IN_STOP && readOrWrite == FOR_WRITE) {
                output.append(QString("\t\tif(%1){\n").arg(IS_DRV_IN_STOP)); //Открыли if(...) {
            }

            QString switchCaseCode = "";
            if(accessType == Constants::AccessType::READ_WRITE_READ_ONLY && readOrWrite == FOR_WRITE) {
                //HR только на чтение: в функции записи оставляем пустой case
            } else if(paramType == Constants::ParamType::COMMON) {
                //Формируем функцию на чтение или запись
                switchCaseCode = (readOrWrite == FOR_READ) ? funcHandlerGen_R(funcName, obj, IQformat, baseValue):
                                                             funcHandlerGen_W(funcName, obj, IQformat, baseValue);
            } else if(paramType == Constants::ParamType::USER) {
                QString userCode = (readOrWrite == FOR_READ) ?
                                       obj[Constants::JsonKeys::Data::USER_CODE_R].toString() :
                                       obj[Constants::JsonKeys::Data::USER_CODE_W].toString();

                // Разбиваем на строки и добавляем отступы к каждой
                const QStringList lines = userCode.split('\n', Qt::SkipEmptyParts);
                for(const QString& line : lines) {
                    switchCaseCode += "\t\t\t" + line + "\n";
                }
            }

            output.append(switchCaseCode);

            if(accessType == Constants::AccessType::READ_WRITE_IN_STOP && readOrWrite == FOR_WRITE) {
                output.append(QString("\t\t}\n")); //Закрыли if(...) {
            }

            //Конец switch case
            output.append("\t\t\tbreak;\n");
            output.append("\t\t}\n");
        }
    }

    //Конец
    output.append("\t\tdefault:\n\t\t\tbreak;\n\t}\n}\n\n");
    return output;
}

QString OutFileGenerator::funcHandlerGen_R(const QString& funcName, const QJsonObject& obj, const QString& IQformat, const QString& baseValue) {
    QString output;
    QString drvDataType = obj[Constants::JsonKeys::Data::DRV_DATA_TYPE].toString();
    QString varName = obj[Constants::JsonKeys::Data::VAR_NAME].toString();
    QString modbusDataType = obj[Constants::JsonKeys::Data::MODBUS_DATA_TYPE].toString();

    if (Constants::drvDataType::isStandartNum(drvDataType) || drvDataType == Constants::drvDataType::IQ0) { //IQ0 обрабатываем как обычный StandartNum
        // Для StandartNum (целочисленных типов) - прямая передача без преобразования
        output.append(QString("\t\t\treg->data = %1;\n").arg(varName));
    } else if (Constants::drvDataType::isIQ(drvDataType) && drvDataType != Constants::drvDataType::IQ0) {
        // Для IQ типов - используем функцию преобразования IQ
        QString iqNumber = IQformatToIQNumber(drvDataType);  // Извлекаем номер из "IQ24" -> "24"
        // Формируем имя функции: "MBedit_IQ24toInt16" или "MBedit_IQ24toUint16"
        QString funcName = QString("MBedit_IQ%1to%2").arg(iqNumber, modbusDataType);
        output.append(QString("\t\t\treg->data = %1(%2, %3, %4, %5);\n")
                          .arg(funcName,
                               varName,
                               obj[Constants::JsonKeys::Data::GAIN].toString(),
                               baseValue,
                               IQformatToBaseQ(IQformat)
                               )
                      );
    } else if (Constants::drvDataType::isFloat(drvDataType)) {
        // Для float - используем функцию преобразования float
        // Формируем имя функции: "MBedit_FloattoInt16" или "MBedit_FloattoUint16"
        QString funcName = QString("MBedit_FloatTo%1").arg(modbusDataType);
        QString limit = (modbusDataType == Constants::ModBusDataType::INT16) ? "32767" : "65535";
        output.append(QString("\t\t\treg->data = %1(%2, %3, %4);\n")
                          .arg(funcName,
                               varName,
                               obj[Constants::JsonKeys::Data::GAIN].toString(),
                               limit
                               )
                      );
    }

    return output;
}

QString OutFileGenerator::funcHandlerGen_W(const QString& funcName, const QJsonObject& obj, const QString& IQformat, const QString& baseValue) {
    QString output;
    QString drvDataType = obj[Constants::JsonKeys::Data::DRV_DATA_TYPE].toString();
    QString varName = obj[Constants::JsonKeys::Data::VAR_NAME].toString();
    QString minValue = obj[Constants::JsonKeys::Data::MIN].toString();
    QString maxValue = obj[Constants::JsonKeys::Data::MAX].toString();
    QString modbusDataType = obj[Constants::JsonKeys::Data::MODBUS_DATA_TYPE].toString();
    if (Constants::drvDataType::isStandartNum(drvDataType)|| drvDataType == Constants::drvDataType::IQ0) { //IQ0 обрабатываем как обычный StandartNum
        // Для StandartNum (целочисленных типов)
        // Определяем тип данных в зависимости от signed/unsigned
        bool isSigned = Constants::drvDataType::isSigned(drvDataType) || drvDataType == Constants::drvDataType::IQ0;
        QString dataType = isSigned ? "int16" : "Uint16";
        output.append(QString("\t\t\t%1 data = reg->data;\n").arg(dataType));
        // Добавляем ограничения по min и max через if
        // Для unsigned типов не добавляем проверку на минимум, если minValue == "0"
        if (!minValue.isEmpty()) {
            bool skipMinCheck = !isSigned && (minValue == "0" || minValue == "0.0");
            if (!skipMinCheck) {
                output.append(QString("\t\t\tif (data < (%1)%2) data = (%1)%2;\n").arg(dataType, minValue));
            }
        }
        if (!maxValue.isEmpty()) {
            output.append(QString("\t\t\tif (data > (%1)%2) data = (%1)%2;\n").arg(dataType, maxValue));
        }
        output.append(QString("\t\t\tMBedit_WriteToValue((void*)&%1, data, sizeof(%1));\n").arg(varName));
    } else if (Constants::drvDataType::isIQ(drvDataType) && drvDataType != Constants::drvDataType::IQ0) {
        // Для IQ типов
        QString iqNumber = IQformatToIQNumber(drvDataType);  // Извлекаем номер из "IQ24" -> "24"
        // Формируем имя функции: "MBedit_Int16toIQ24" или "MBedit_Uint16toIQ24"
        QString funcName = QString("MBedit_%1toIQ%2").arg(modbusDataType, iqNumber);
        QString min = minValue.isEmpty() ? "-1e38f" : minValue;
        QString max = maxValue.isEmpty() ? "1e38f" : maxValue;
        output.append(QString("\t\t\tint32 data = %1(reg->data, %2, %3, %4, %5, %6);\n")
                          .arg(funcName,
                               obj[Constants::JsonKeys::Data::GAIN].toString(),
                               baseValue,
                               IQformatToBaseQ(IQformat),
                               max,
                               min
                               )
                      );
        output.append(QString("\t\t\tMBedit_WriteToValue((void*)&%1, data, sizeof(%1));\n").arg(varName));
    } else if (Constants::drvDataType::isFloat(drvDataType)) {
        // Для float
        // Формируем имя функции: "MBedit_Int16toFloat" или "MBedit_Uint16toFloat"
        QString funcName = QString("MBedit_%1toFloat").arg(modbusDataType);
        QString min = minValue.isEmpty() ? "-1e38f" : minValue;
        QString max = maxValue.isEmpty() ? "1e38f" : maxValue;
        output.append(QString("\t\t\tfloat data = %1(reg->data, %2, %3, %4);\n")
                          .arg(funcName,
                               obj[Constants::JsonKeys::Data::GAIN].toString(),
                               max,
                               min
                               )
                      );
        output.append(QString("\t\t\tMBedit_WriteToValue((void*)&%1, data, sizeof(%1));\n").arg(varName));
    }
    return output;
}

QString OutFileGenerator::arrayGen(const QString& arrName, const QStringList& targetAccessTypes, const QJsonArray& data) {
    QString output;

    //Начало массива
    output.append("TModbusSlaveDictObj " + arrName + "[]=\n\{\n");

    for(const QJsonValue &val : std::as_const(data)) {

        QJsonObject obj = val.toObject();
        QString paramType = obj[Constants::JsonKeys::Data::PARAM_TYPE].toString();
        if (paramType != Constants::ParamType::COMMON && paramType != Constants::ParamType::USER) {
            continue;
        }

        QString accessType = obj[Constants::JsonKeys::Data::ACCESS_TYPE].toString();

        if(targetAccessTypes.contains(accessType)) { //Нашли объект с нужным типом
            QString comment = paramType == Constants::ParamType::COMMON ? obj[Constants::JsonKeys::Data::VAR_NAME].toString() : Constants::UiText::USER_CODE;
            QString addressDec = obj[Constants::JsonKeys::Data::ADDRESS_DEC].toString();
            output.append(QString("\t%1, 0,   //%2\n").arg(addressDec, comment));
        }
    }

    //Конец
    output.append("\t0, 0xFFFF   //end\n};\n\n");
    return output;
}

void OutFileGenerator::setError(const QString& message) {
    lastError = message;
}

QString OutFileGenerator::getLastError() {
    return lastError;
}

QString OutFileGenerator::getLastDirectory() const {
    QSettings settings("MPEI", "modbusEdit");
    QString lastDir = settings.value("lastDirFileGen", QDir::homePath()).toString();
    return lastDir;
}

void OutFileGenerator::saveLastDirectory(const QString& path) {
    QSettings settings("MPEI", "modbusEdit");
    QFileInfo fileInfo(path);
    settings.setValue("lastDirFileGen", fileInfo.absolutePath());
}

QString OutFileGenerator::IQformatToBaseQ(const QString& str) {
    int dotIndex = str.indexOf('.');
    if (dotIndex == -1) {
        return "0";  // Нет точки - дробная часть = 0
    }
    return str.mid(dotIndex + 1);  // Всё после точки
}

QString OutFileGenerator::IQformatToIQNumber(const QString& str) {
    // Извлекаем номер из строки типа "IQ24" -> "24"
    if (str.startsWith("IQ")) {
        return str.mid(2);  // Всё после "IQ"
    }
    return str;
}

QString OutFileGenerator::restoreLastGenFilePath() {
    QString fileGenDir = getLastDirectory();
    currentGenFilePath = fileGenDir + "/MBedit.c";
    return currentGenFilePath;
}
