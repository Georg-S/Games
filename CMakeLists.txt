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

if(DEFINED ENV{BOOST_ROOT} AND NOT CMAKE_PREFIX_PATH)
    list(APPEND CMAKE_PREFIX_PATH "$ENV{BOOST_ROOT}")
endif()

add_subdirectory(Networking EXCLUDE_FROM_ALL)

add_subdirectory(common)

if(GAMES_BUILD_CLIENT)
    add_subdirectory(client)
endif()

if(GAMES_BUILD_SERVER)
    add_subdirectory(server)
endif()

