cmake_minimum_required(VERSION 3.21)
project(Games VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS_JSON ON)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)
include(GNUInstallDirs)

option(GAMES_BUILD_CLIENT "Build the Qt client application" ON)
option(GAMES_BUILD_SERVER "Build the (non-Qt) server application" ON)

add_subdirectory(common)

if(GAMES_BUILD_CLIENT)
    add_subdirectory(client)
endif()

if(GAMES_BUILD_SERVER)
    add_subdirectory(server)
endif()

