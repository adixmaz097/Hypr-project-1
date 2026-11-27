cmake_minimum_required(VERSION 3.21)
project(Bond VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

add_library(bond_runner STATIC
    src/buildrunner.cpp src/buildrunner.h
    src/cmakeproject.cpp src/cmakeproject.h
)
target_link_libraries(bond_runner PUBLIC Qt6::Core)
target_include_directories(bond_runner PUBLIC src)

add_executable(Bond WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/mainwindow.cpp src/mainwindow.h
    src/editor.cpp src/editor.h
    src/workspacechrome.cpp src/workspacechrome.h
    src/activityviews.cpp src/activityviews.h
    assets/bond.qrc
)
if(WIN32)
    enable_language(RC)
    target_sources(Bond PRIVATE assets/bond.rc)
    target_include_directories(Bond PRIVATE assets)
endif()
target_link_libraries(Bond PRIVATE Qt6::Widgets bond_runner)
set_target_properties(Bond PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME Bond
    MACOSX_BUNDLE_GUI_IDENTIFIER dev.bond.ide
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
)

include(CTest)
if(BUILD_TESTING)
    add_executable(bond_runner_test tests/buildrunner_test.cpp)
    target_link_libraries(bond_runner_test PRIVATE bond_runner)
    add_test(NAME bond.runner COMMAND bond_runner_test)
    set_tests_properties(bond.runner PROPERTIES TIMEOUT 45 SKIP_RETURN_CODE 77)
    add_executable(bond_cmakeproject_test tests/cmakeproject_test.cpp)
    target_link_libraries(bond_cmakeproject_test PRIVATE bond_runner)
    add_test(NAME bond.cmake_project COMMAND bond_cmakeproject_test)
    set_tests_properties(bond.cmake_project PROPERTIES TIMEOUT 90 SKIP_RETURN_CODE 77)
    add_executable(bond_debugger_test tests/debugger_test.cpp)
    target_link_libraries(bond_debugger_test PRIVATE bond_runner)
    add_test(NAME bond.debugger_protocol COMMAND bond_debugger_test)
    add_test(NAME bond.debugger_native COMMAND bond_debugger_test --native-gdb)
    set_tests_properties(bond.debugger_protocol bond.debugger_native PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77)
    add_executable(bond_activities_test tests/activityviews_test.cpp src/activityviews.cpp src/activityviews.h)
    target_include_directories(bond_activities_test PRIVATE src)
    target_link_libraries(bond_activities_test PRIVATE Qt6::Widgets)
    add_test(NAME bond.activities COMMAND bond_activities_test)
    set_tests_properties(bond.activities PROPERTIES TIMEOUT 22 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME bond.ui_smoke COMMAND Bond --smoke-test)
    set_tests_properties(bond.ui_smoke PROPERTIES TIMEOUT 15 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
