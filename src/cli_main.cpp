// Точка входа консольного modbusEdit-cli.exe. Это тот же режим командной строки,
// что и у modbusEdit.exe (Cli::run), но собранный с консольной подсистемой Windows:
// PowerShell и cmd дожидаются завершения процесса и получают код выхода.
#include "cli.h"

int main(int argc, char *argv[])
{
    return Cli::run(argc, argv);
}
