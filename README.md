# modbusEdit

Редактор Modbus-профилей (JSON) и генератор `MBedit.c` для прошивок.
Qt 6.10.2, MinGW 64-bit (`C:\Qt\Tools\mingw1310_64`), CMake + Ninja.
После сборки `deploy.bat` копирует exe в `Release/` и запускает `windeployqt`:

- `Release/modbusEdit.exe` — программа с окном;
- `Release/modbusEdit-cli.exe` — консольный режим для скриптов и агентов.

## Режим командной строки

`modbusEdit-cli.exe` генерирует `MBedit.c` из JSON-профиля без окна тем же кодом, что и
кнопка «Генерировать» (`OutFileGenerator`, `Cli::run`).

```
Release/modbusEdit-cli.exe --generate <profile.json> --out <MBedit.c> [--encoding utf8|cp1251] [--keep-header]
Release/modbusEdit-cli.exe --help
```

| Параметр | Что делает |
|---|---|
| `-g`, `--generate <файл>` | JSON-профиль |
| `-o`, `--out <файл>` | выходной `MBedit.c` (перезаписывается) |
| `-e`, `--encoding utf8\|cp1251` | кодировка вывода, по умолчанию `utf8` (как в GUI) |
| `-k`, `--keep-header` | взять ручную шапку (копирайт и т.п.) из существующего `--out`: всё до строки `#include "MBedit.h"` включительно. Без флага пишется стандартная шапка, как в GUI |
| `-h`, `--help` | справка |

Код выхода: `0` — успех, `1` — ошибка профиля/генерации, `2` — неверные аргументы.
Ошибки и предупреждения идут в stderr, итог — в stdout (UTF-8 при перенаправлении).
Переводы строк в `MBedit.c` — CRLF, как при генерации из окна.

Пример — перегенерировать `MBedit.c` прошивки, сохранив шапку файла:

```
Release/modbusEdit-cli.exe --generate Profiles/MODBUS_profile.json --out Vsrc/Modbus/MBedit.c --keep-header
```

Те же параметры понимает и `modbusEdit.exe` (окно при этом не открывается), но это
GUI-приложение Windows: Git Bash его дожидается, а PowerShell и cmd — нет
(нужен `Start-Process -Wait -NoNewWindow -PassThru`). Поэтому из скриптов используйте
`modbusEdit-cli.exe`.
