cmake_minimum_required(VERSION 3.16)
project(skud_qt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt5 COMPONENTS Widgets REQUIRED)
find_package(PostgreSQL REQUIRED)

add_executable(skud_qt
    src/main.cpp
    src/Security.cpp
    src/Database.cpp
    src/StatsExporter.cpp
    src/BackupManager.cpp
    src/LoginWindow.cpp
    src/MainWindow.cpp

    # Заголовки с Q_OBJECT для AUTOMOC
    include/Types.h
    include/Security.h
    include/Database.h
    include/StatsExporter.h
    include/BackupManager.h
    include/LoginWindow.h
    include/MainWindow.h
)

target_include_directories(skud_qt PRIVATE include)
target_link_libraries(skud_qt PRIVATE Qt5::Widgets)

if (TARGET PostgreSQL::PostgreSQL)
    target_link_libraries(skud_qt PRIVATE PostgreSQL::PostgreSQL)
else()
    target_include_directories(skud_qt PRIVATE ${PostgreSQL_INCLUDE_DIRS})
    target_link_libraries(skud_qt PRIVATE ${PostgreSQL_LIBRARIES})
endif()