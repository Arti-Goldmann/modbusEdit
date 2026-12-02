#include "cli.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QString>
#include <QStringList>

#include "jsonprofilemanager.h"
#include "outfilegenerator.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

const char* HELP_TEXT =
    "modbusEdit - редактор Modbus-профилей и генератор MBedit.c\n"
    "\n"
    "modbusEdit.exe без аргументов открывает окно. Для скриптов используйте\n"
    "консольный modbusEdit-cli.exe (тот же код, но оболочка дожидается завершения).\n"
    "\n"
    "Режим командной строки:\n"
    "  modbusEdit-cli --generate <profile.json> --out <MBedit.c> [--encoding utf8|cp1251] [--keep-header]\n"
    "\n"
    "Параметры:\n"
    "  -g, --generate <файл>   JSON-профиль, из которого генерируется MBedit.c\n"
    "  -o, --out <файл>        выходной файл MBedit.c (перезаписывается)\n"
    "  -e, --encoding <кодир.> кодировка выходного файла: utf8 (по умолчанию) или cp1251\n"
    "  -k, --keep-header       сохранить ручную шапку существующего выходного файла:\n"
    "                          всё до строки #include \"MBedit.h\" включительно\n"
    "  -h, --help              эта справка\n"
    "\n"
    "Генерация та же, что у кнопки \"Генерировать\" в окне программы.\n"
    "Код выхода: 0 - успех, 1 - ошибка профиля или генерации, 2 - неверные аргументы.\n"
    "Сообщения об ошибках пишутся в stderr (UTF-8 при перенаправлении в файл/канал).\n";

#ifdef Q_OS_WIN
// Приложение собрано как GUI (WIN32_EXECUTABLE), поэтому при запуске из консоли
// без перенаправления у процесса нет stdout/stderr. В этом случае подключаемся
// к консоли родителя. Перенаправленные в файл/канал потоки оставляем как есть.
bool isValidHandle(HANDLE h) {
    return h != nullptr && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN;
}

void attachParentConsoleIfNeeded() {
    const bool outOk = isValidHandle(GetStdHandle(STD_OUTPUT_HANDLE));
    const bool errOk = isValidHandle(GetStdHandle(STD_ERROR_HANDLE));
    if (outOk && errOk) {
        return;
    }
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
        return;
    }
    HANDLE conOut = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (conOut == INVALID_HANDLE_VALUE) {
        return;
    }
    if (!outOk) {
        SetStdHandle(STD_OUTPUT_HANDLE, conOut);
    }
    if (!errOk) {
        SetStdHandle(STD_ERROR_HANDLE, conOut);
    }
}

void writeTo(DWORD stdHandleId, const QString& text) {
    HANDLE h = GetStdHandle(stdHandleId);
    if (!isValidHandle(h)) {
        return;
    }
    DWORD written = 0;
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode)) {
        // Консоль: пишем UTF-16 напрямую, чтобы кириллица не зависела от кодовой страницы
        WriteConsoleW(h, reinterpret_cast<const wchar_t*>(text.utf16()), DWORD(text.size()), &written, nullptr);
    } else {
        // Файл или канал: UTF-8
        const QByteArray bytes = text.toUtf8();
        WriteFile(h, bytes.constData(), DWORD(bytes.size()), &written, nullptr);
    }
}

void printOut(const QString& text) { writeTo(STD_OUTPUT_HANDLE, text); }
void printErr(const QString& text) { writeTo(STD_ERROR_HANDLE, text); }
#else
void attachParentConsoleIfNeeded() {}
void printOut(const QString& text) { fputs(text.toUtf8().constData(), stdout); fflush(stdout); }
void printErr(const QString& text) { fputs(text.toUtf8().constData(), stderr); fflush(stderr); }
#endif

void printError(const QString& message) {
    printErr("Ошибка: " + message + "\n");
}

struct Options {
    QString profilePath;
    QString outPath;
    OutFileGenerator::OutputEncoding encoding = OutFileGenerator::OutputEncoding::Utf8;
    bool keepHeader = false;
    bool help = false;
};

// Разбор аргументов. Поддерживаются формы "--opt значение" и "--opt=значение".
bool parseArgs(const QStringList& args, Options& opt, QString& error) {
    for (int i = 0; i < args.size(); ++i) {
        QString name = args[i];
        QString value;
        bool hasInlineValue = false;
        if (name.startsWith("--")) {
            const qsizetype eq = name.indexOf('=');
            if (eq > 0) {
                value = name.mid(eq + 1);
                name = name.left(eq);
                hasInlineValue = true;
            }
        }

        auto takeValue = [&](QString& target) -> bool {
            if (hasInlineValue) {
                target = value;
            } else if (i + 1 < args.size()) {
                target = args[++i];
            } else {
                error = QString("для параметра %1 не указано значение").arg(name);
                return false;
            }
            if (target.isEmpty()) {
                error = QString("для параметра %1 указано пустое значение").arg(name);
                return false;
            }
            return true;
        };

        if (name == "-h" || name == "--help" || name == "-?" || name == "/?") {
            opt.help = true;
        } else if (name == "-g" || name == "--generate") {
            if (!takeValue(opt.profilePath)) return false;
        } else if (name == "-o" || name == "--out") {
            if (!takeValue(opt.outPath)) return false;
        } else if (name == "-e" || name == "--encoding") {
            QString enc;
            if (!takeValue(enc)) return false;
            enc = enc.toLower();
            if (enc == "utf8" || enc == "utf-8") {
                opt.encoding = OutFileGenerator::OutputEncoding::Utf8;
            } else if (enc == "cp1251" || enc == "windows-1251") {
                opt.encoding = OutFileGenerator::OutputEncoding::Cp1251;
            } else {
                error = QString("неизвестная кодировка: %1 (допустимо utf8 или cp1251)").arg(enc);
                return false;
            }
        } else if (name == "-k" || name == "--keep-header") {
            opt.keepHeader = true;
        } else {
            error = QString("неизвестный параметр: %1").arg(args[i]);
            return false;
        }
    }
    return true;
}

} // namespace

namespace Cli {

bool isCliInvocation(int argc, char* argv[]) {
    if (argc < 2) {
        return false;
    }
    // Однодефисные параметры Qt (-style, -platform ...) оставляем GUI,
    // всё, что начинается с "--", и короткие ключи CLI - режим командной строки.
    const QString first = QString::fromLocal8Bit(argv[1]);
    static const QStringList shortKeys = {"-h", "-?", "/?", "-g", "-o", "-e", "-k"};
    return first.startsWith("--") || shortKeys.contains(first);
}

int run(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    attachParentConsoleIfNeeded();

    Options opt;
    QString error;
    if (!parseArgs(QCoreApplication::arguments().mid(1), opt, error)) {
        printError(error);
        printErr("Справка: modbusEdit --help\n");
        return 2;
    }
    if (opt.help) {
        printOut(QString::fromUtf8(HELP_TEXT));
        return 0;
    }
    if (opt.profilePath.isEmpty() || opt.outPath.isEmpty()) {
        printError("нужно указать --generate <profile.json> и --out <MBedit.c>");
        printErr("Справка: modbusEdit --help\n");
        return 2;
    }

    // Профиль читаем тем же менеджером, что и GUI, но не трогаем настройки окна
    JsonProfileManager profileManager(nullptr);
    auto profileOpt = profileManager.readProfileFormPath(opt.profilePath, false);
    if (!profileOpt.has_value()) {
        printError(profileManager.getLastError());
        return 1;
    }
    const QJsonArray data = profileOpt.value().data;
    const QJsonArray baseValues = profileOpt.value().baseValues;
    if (data.isEmpty()) {
        printError(QString("Пустой профиль: %1").arg(opt.profilePath));
        return 1;
    }

    OutFileGenerator generator(nullptr);
    generator.setGenFilePath(opt.outPath);
    generator.setOutputEncoding(opt.encoding);
    generator.setKeepHeader(opt.keepHeader);
    if (!generator.generate(data, baseValues)) {
        printError(generator.getLastError());
        return 1;
    }
    if (!generator.getLastWarning().isEmpty()) {
        printErr("Предупреждение: " + generator.getLastWarning() + "\n");
    }

    printOut(QString("Сгенерирован %1 из %2\n")
                 .arg(QFileInfo(opt.outPath).absoluteFilePath(), QFileInfo(opt.profilePath).absoluteFilePath()));
    return 0;
}

} // namespace Cli
