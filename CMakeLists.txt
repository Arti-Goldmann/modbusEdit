cmake_minimum_required(VERSION 3.16)

project(modbusEdit VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Set AutoUIC search paths
set(CMAKE_AUTOUIC_SEARCH_PATHS ${CMAKE_CURRENT_SOURCE_DIR})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Concurrent)
# CorePrivate нужен для QZipReader/QZipWriter (чтение/запись .xlsx)
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS CorePrivate)

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

set(PROJECT_SOURCES
        src/main.cpp
        src/mainwindow.cpp
        include/mainwindow.h
        ${CMAKE_CURRENT_SOURCE_DIR}/mainwindow.ui
        resources.qrc
)

# Иконка exe-файла в Windows. Ресурсный .rc генерируем при сборке
# (в .gitignore стоит *.rc). ModBus.ico на деле PNG, поэтому для exe
# отдельный настоящий modbusEdit.ico (сделан из ModBus.png).
if(WIN32)
    set(APP_ICON_RC "${CMAKE_CURRENT_BINARY_DIR}/app_icon.rc")
    file(WRITE "${APP_ICON_RC}" "IDI_ICON1 ICON \"${CMAKE_CURRENT_SOURCE_DIR}/modbusEdit.ico\"
")
    list(APPEND PROJECT_SOURCES "${APP_ICON_RC}")
endif()

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(modbusEdit
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
        profile.json
        include/constants.h
        include/addressconverter.h src/addressconverter.cpp
        include/usercodeeditordialog.h src/usercodeeditordialog.cpp
        include/tablemanager.h src/tablemanager.cpp
        include/profileoperations.h src/profileoperations.cpp
        include/outfilegenerator.h src/outfilegenerator.cpp
        include/jsonprofilemanager.h src/jsonprofilemanager.cpp
        include/comboboxdelegate.h src/comboboxdelegate.cpp
        include/dynamiccomboboxdelegate.h src/dynamiccomboboxdelegate.cpp
        include/excelexchange.h src/excelexchange.cpp
        include/excelcolumnsdialog.h src/excelcolumnsdialog.cpp
        include/notedelegate.h src/notedelegate.cpp
        include/cli.h src/cli.cpp
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET modbusEdit APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation
else()
    if(ANDROID)
        add_library(modbusEdit SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(modbusEdit
            ${PROJECT_SOURCES}
        )
    endif()
endif()

target_link_libraries(modbusEdit PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::CorePrivate)

# Консольный вариант режима командной строки для скриптов и агентов.
# Код тот же (Cli::run + OutFileGenerator), отличается только подсистема Windows:
# modbusEdit.exe - GUI-приложение, и PowerShell/cmd не ждут его завершения,
# а modbusEdit-cli.exe - консольное, код выхода и вывод доступны сразу.
add_executable(modbusEdit-cli
    src/cli_main.cpp
    include/cli.h src/cli.cpp
    include/outfilegenerator.h src/outfilegenerator.cpp
    include/jsonprofilemanager.h src/jsonprofilemanager.cpp
    include/constants.h
)
target_link_libraries(modbusEdit-cli PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.modbusEdit)
endif()
set_target_properties(modbusEdit PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS modbusEdit
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(modbusEdit)
endif()

# Locate windeployqt next to qmake of the active Qt kit
get_target_property(_qmake_exe Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
get_filename_component(_qt_bin_dir "${_qmake_exe}" DIRECTORY)

# Deploy to the Release folder on every build (not only when the exe relinks).
# A custom target with no output is always considered out of date, so Build/Run
# in Qt Creator always refreshes Release even if sources didn't change.
# Pass the actual built exe path and Qt bin dir so the script is kit-agnostic.
add_custom_target(deploy_release ALL
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/deploy.bat
            "$<TARGET_FILE:modbusEdit>"
            "${_qt_bin_dir}"
            "$<TARGET_FILE:modbusEdit-cli>"
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Deploying modbusEdit to Release folder..."
    VERBATIM
)
add_dependencies(deploy_release modbusEdit modbusEdit-cli)
