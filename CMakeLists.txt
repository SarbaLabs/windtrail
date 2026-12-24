cmake_minimum_required(VERSION 3.20)

project(windtrail VERSION 1.0.0 LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "WindTrail currently supports Linux only.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Select Qt before KDEInstallDirs can probe a co-installed Qt 5.
# Qt6Qml (via KF6Config) also checks the default for versionless commands.
set(QT_DEFAULT_MAJOR_VERSION 6)
set(QT_MAJOR_VERSION 6)
find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

# Ask the selected Qt installation for its plugin path via ECM. On Arch,
# qtpaths6 is installed alongside Qt and need not be on PATH.
set(KDE_INSTALL_USE_QT_SYS_PATHS ON)
include(KDEInstallDirs)
option(BUILD_TESTING "Build WindTrail tests" OFF)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(FeatureSummary)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(KF6 REQUIRED COMPONENTS CoreAddons Config KCMUtils I18n)
find_package(KWin 6.7 REQUIRED)
find_package(epoxy REQUIRED)

add_subdirectory(src)
ki18n_install(po)

if(BUILD_TESTING)
    enable_testing()
    add_executable(windtrail_check tests/plugins.cpp)
    target_link_libraries(windtrail_check PRIVATE KWin::kwin KF6::KCMUtils KF6::ConfigCore)
    foreach(lang IN ITEMS en fr pt_BR)
        add_test(NAME settings_${lang} COMMAND windtrail_check
            $<TARGET_FILE:proxyx_windtrail> $<TARGET_FILE:kwin_proxyx_windtrail_config>)
        set_tests_properties(settings_${lang} PROPERTIES
            ENVIRONMENT "LC_ALL=en_US.UTF-8;LANGUAGE=${lang};XDG_DATA_DIRS=${CMAKE_BINARY_DIR}:/usr/share;QT_FORCE_STDERR_LOGGING=1")
    endforeach()
    add_executable(trail_check tests/trail.cpp)
    target_link_libraries(trail_check PRIVATE windtrail_common)
    add_test(NAME trajectory COMMAND trail_check)
    add_test(NAME removal COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/tests/removal.sh"
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts/uninstall.sh")

    add_executable(ribbon_check tests/renderer.cpp)
    target_link_libraries(ribbon_check PRIVATE windtrail_renderer)
    add_test(NAME rendering COMMAND ribbon_check)
    set_tests_properties(rendering PROPERTIES SKIP_RETURN_CODE 77
        ENVIRONMENT "LIBGL_ALWAYS_SOFTWARE=1;QT_FORCE_STDERR_LOGGING=1")
endif()

message(STATUS "WindTrail version: ${PROJECT_VERSION}")
message(STATUS "Building for Qt ${Qt6_VERSION}, KWin ${KWin_VERSION}")
message(STATUS "Qt plugin directory: ${KDE_INSTALL_FULL_PLUGINDIR}")
feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
