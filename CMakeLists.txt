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
option(GAMES_BUILD_TESTS "Build and register unit tests" ON)

if(GAMES_BUILD_TESTS)
    enable_testing()
    set(NETWORKING_BUILD_TESTS ON CACHE BOOL "Build Networking test executables" FORCE)
endif()

if(DEFINED ENV{BOOST_ROOT} AND NOT CMAKE_PREFIX_PATH)
    list(APPEND CMAKE_PREFIX_PATH "$ENV{BOOST_ROOT}")
endif()

if(NOT DEFINED OPENSSL_ROOT_DIR)
    if(DEFINED ENV{OPENSSL_ROOT_DIR})
        set(OPENSSL_ROOT_DIR "$ENV{OPENSSL_ROOT_DIR}")
    elseif(WIN32 AND EXISTS "C:/Program Files/OpenSSL-Win64")
        set(OPENSSL_ROOT_DIR "C:/Program Files/OpenSSL-Win64")
    endif()
endif()

add_subdirectory(Networking EXCLUDE_FROM_ALL)
if(GAMES_BUILD_TESTS)
    include("${CMAKE_CURRENT_SOURCE_DIR}/Networking/third_party/doctest/doctest.cmake")
    if(TARGET NetworkingTest)
        set_target_properties(NetworkingTest PROPERTIES EXCLUDE_FROM_ALL FALSE)
    endif()
endif()

add_subdirectory(GameCore)
add_subdirectory(common)

if(GAMES_BUILD_CLIENT)
    add_subdirectory(client)
endif()

if(GAMES_BUILD_SERVER)
    add_subdirectory(server)
endif()

