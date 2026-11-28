# Qt-free server application. Deliberately no Qt here.
set(SERVER_LIB_HEADERS
    include/Accounts/AccountService.hpp
    include/Accounts/UserRepository.hpp
    include/Bots/BotWorker.hpp
    include/Lobby/RoomManager.hpp
    include/Stats/StatsRepository.hpp
    include/GameServer.hpp
    include/ServerConfig.hpp
)

set(SERVER_LIB_SOURCES
    src/Accounts/AccountService.cpp
    src/Accounts/UserRepository.cpp
    src/Bots/BotWorker.cpp
    src/Lobby/RoomManager.cpp
    src/Stats/StatsRepository.cpp
    src/GameServer.cpp
    src/ServerConfig.cpp
)

add_library(GamesServerLib STATIC
    ${SERVER_LIB_SOURCES}
    ${SERVER_LIB_HEADERS}
)
target_include_directories(GamesServerLib PUBLIC include)
target_link_libraries(GamesServerLib PUBLIC GamesCommon GameCore)
target_compile_features(GamesServerLib PUBLIC cxx_std_17)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SERVER_LIB_HEADERS} ${SERVER_LIB_SOURCES})

add_executable(GamesServer
    src/main.cpp
)
target_link_libraries(GamesServer PRIVATE GamesServerLib)
target_compile_features(GamesServer PRIVATE cxx_std_17)

if(MSVC)
    target_compile_options(GamesServerLib PRIVATE "/MP")
    target_compile_options(GamesServer PRIVATE "/MP")
endif()

install(TARGETS GamesServer
    RUNTIME DESTINATION . COMPONENT Server
)

if(GAMES_BUILD_TESTS)
    add_executable(ServerTest
        tests/AccountTests.cpp
        tests/BotTests.cpp
        tests/LobbyTests.cpp
        tests/GameSessionTests.cpp
        tests/StatsTests.cpp
        tests/ReconnectTests.cpp
    )
    target_link_libraries(ServerTest PRIVATE GamesServerLib doctest::doctest)
    set_target_properties(ServerTest PROPERTIES FOLDER "Tests")
    doctest_discover_tests(ServerTest TEST_PREFIX "Server.")
endif()

# Default server configuration
set(GAMES_SERVER_CONFIG "${CMAKE_SOURCE_DIR}/config/server.ini")
if(EXISTS "${GAMES_SERVER_CONFIG}")
    add_custom_command(TARGET GamesServer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GamesServer>/config"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${GAMES_SERVER_CONFIG}" "$<TARGET_FILE_DIR:GamesServer>/config/server.ini"
    )
    install(FILES "${GAMES_SERVER_CONFIG}"
        DESTINATION "config"
        COMPONENT Server
    )
endif()

# Public server certificate (server.key is secret and is NEVER copied or installed by CMake)
set(GAMES_SERVER_CERT "${CMAKE_SOURCE_DIR}/config/server.crt")
install(FILES "${GAMES_SERVER_CERT}"
    DESTINATION "config"
    COMPONENT Server
    OPTIONAL
)
if(EXISTS "${GAMES_SERVER_CERT}")
    add_custom_command(TARGET GamesServer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GamesServer>/config"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${GAMES_SERVER_CERT}" "$<TARGET_FILE_DIR:GamesServer>/config/server.crt"
    )
else()
    message(STATUS "TLS server certificate not found at ${GAMES_SERVER_CERT} (run Networking/tools/generate_certificates.ps1 or .sh to create it)")
endif()
