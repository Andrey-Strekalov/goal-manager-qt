cmake_minimum_required(VERSION 3.19)
project(goal-manager VERSION 1.0.0 LANGUAGES CXX)
include(GNUInstallDirs)
include(CTest)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Widgets Sql Network)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

set(GOAL_MANAGER_UI_SOURCES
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

qt_add_executable(goal-manager WIN32 MACOSX_BUNDLE src/main.cpp ${GOAL_MANAGER_UI_SOURCES})
if(WIN32)
    enable_language(RC)
    target_sources(goal-manager PRIVATE resources/goal-manager.rc)
    set_property(SOURCE resources/goal-manager.rc APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/goal-manager.ico")
endif()

set_property(TARGET goal-manager PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui")

target_link_libraries(goal-manager
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Sql
        Qt::Network
)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(goal-manager-tests
        tests/core_tests.cpp
        src/core/goalcalculator.cpp
        src/core/goalvalidator.cpp
        src/core/goaldatabase.cpp
        src/core/goalstorage.cpp
        src/core/projectio.cpp
    )
    target_include_directories(goal-manager-tests PRIVATE src/core)
    target_link_libraries(goal-manager-tests PRIVATE Qt::Core Qt::Sql Qt::Test)
    add_test(NAME goal-manager-core COMMAND goal-manager-tests)

    qt_add_executable(goal-manager-ui-smoke tests/ui_smoke.cpp ${GOAL_MANAGER_UI_SOURCES})
    set_property(TARGET goal-manager-ui-smoke PROPERTY
        AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui")
    target_include_directories(goal-manager-ui-smoke PRIVATE src)
    target_link_libraries(goal-manager-ui-smoke PRIVATE Qt::Widgets Qt::Network Qt::Sql Qt::Test)
    add_test(NAME goal-manager-ui-smoke COMMAND goal-manager-ui-smoke)
    set_tests_properties(goal-manager-ui-smoke PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()

install(TARGETS goal-manager
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

if(Qt6_VERSION VERSION_LESS 6.5)
    set(deploy_output_argument FILENAME_VARIABLE)
else()
    set(deploy_output_argument OUTPUT_SCRIPT)
endif()

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
qt_generate_deploy_app_script(
    TARGET goal-manager
    ${deploy_output_argument} deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
endif()

install(FILES examples/demo-goals.json
    DESTINATION ${CMAKE_INSTALL_DATADIR}/goal-manager/examples)

# System Qt dependencies are resolved from ELF by dpkg-shlibdeps.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Windows checkouts may use CRLF, desktop files require LF on Linux.
    configure_file(resources/goal-manager.desktop
        "${CMAKE_CURRENT_BINARY_DIR}/goal-manager.desktop" @ONLY NEWLINE_STYLE UNIX)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/goal-manager.desktop"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES resources/goal-manager.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
    set(CPACK_GENERATOR DEB)
    set(CPACK_PACKAGE_NAME goal-manager)
    set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
    set(CPACK_PACKAGE_CONTACT "Andrey Strekalov")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Desktop goal and deadline manager")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Andrey Strekalov")
    set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt6sql6-sqlite, qt6-qpa-plugins")
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland")
    include(CPack)
endif()
