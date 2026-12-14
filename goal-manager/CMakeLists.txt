cmake_minimum_required(VERSION 3.19)
project(goal-manager LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Sql Network)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

qt_add_executable(goal-manager
    WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/windows/mainwindow.cpp
    src/windows/mainwindow.h
    src/ui/mainwindow.ui
    src/ui/goaltimelinewidget.cpp
    src/ui/goaltimelinewidget.h
    src/ui/loadingspinner.cpp
    src/ui/loadingspinner.h
    src/ui/busyoverlay.cpp
    src/ui/busyoverlay.h
    src/ui/toastnotification.cpp
    src/ui/toastnotification.h
    src/ui/fadedialog.cpp
    src/ui/fadedialog.h
    resources/resources.qrc
    src/core/step.h
    src/core/step.cpp
    src/core/goal.h
    src/core/goalvalidator.h
    src/core/goalvalidator.cpp
    src/core/goalcalculator.h
    src/core/goalcalculator.cpp
    src/core/itemdelegate.h
    src/core/itemdelegate.cpp
    src/core/numericfilter.h
    src/core/numericfilter.cpp
    src/core/hoverfilter.h
    src/core/hoverfilter.cpp
    src/core/goalimporter.h
    src/core/goalimporter.cpp
    src/core/goalstorage.h
    src/core/goalstorage.cpp
    src/core/goaldatabase.h
    src/core/goaldatabase.cpp
    src/core/logger.h
    src/core/logger.cpp
    src/core/udpsync.h
    src/core/udpsync.cpp
    src/core/holidayclient.h
    src/core/holidayclient.cpp
    src/core/projectio.h
    src/core/projectio.cpp
    src/ui/filemanagerwidget.h
    src/ui/filemanagerwidget.cpp
    src/ui/toolspanel.h
    src/ui/toolspanel.cpp
)

set_property(TARGET goal-manager PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui")

target_link_libraries(goal-manager
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Sql
        Qt::Network
)

install(TARGETS goal-manager
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET goal-manager
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
