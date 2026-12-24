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
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(FeatureSummary)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(KF6 REQUIRED COMPONENTS CoreAddons Config KCMUtils)
find_package(KWin 6.7 REQUIRED)
find_package(epoxy REQUIRED)

add_subdirectory(src)

if(BUILD_TESTING)
    add_executable(windtrail_check EXCLUDE_FROM_ALL tests/plugins.cpp)
    target_link_libraries(windtrail_check PRIVATE KWin::kwin KF6::KCMUtils KF6::ConfigCore)
endif()

message(STATUS "WindTrail version: ${PROJECT_VERSION}")
message(STATUS "Building for Qt ${Qt6_VERSION}, KWin ${KWin_VERSION}")
message(STATUS "Qt plugin directory: ${KDE_INSTALL_FULL_PLUGINDIR}")
feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
