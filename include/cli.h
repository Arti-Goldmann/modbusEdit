#ifndef CLI_H
#define CLI_H

// Режим командной строки modbusEdit: генерация MBedit.c из JSON-профиля без окна.
// Используется тот же OutFileGenerator, что и кнопка "Генерировать" в GUI.
namespace Cli {

// true - аргументы относятся к режиму командной строки (окно не показываем)
bool isCliInvocation(int argc, char* argv[]);

// Выполнить команду. Возвращает код выхода процесса:
// 0 - успех, 1 - ошибка чтения профиля/генерации, 2 - неверные аргументы
int run(int argc, char* argv[]);

}

#endif // CLI_H
