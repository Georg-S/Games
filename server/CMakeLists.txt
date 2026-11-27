# Qt-free server application. Deliberately no Qt here.
set(HEADERS
    include/GameServer.hpp
    include/ServerConfig.hpp
)

set(SOURCES
    src/GameServer.cpp
    src/main.cpp
    src/ServerConfig.cpp
)

add_executable(GamesServer
    ${SOURCES}
    ${HEADERS}
)

target_include_directories(GamesServer PRIVATE include)
target_link_libraries(GamesServer PRIVATE GamesCommon)

target_compile_features(GamesServer PRIVATE cxx_std_17)

source_group("\\Header Files" FILES ${HEADERS})
source_group("\\Source Files" FILES ${SOURCES})
source_group("Other" REGULAR_EXPRESSION "\\.h$|\\.cpp$|\\.stamp$|\\.rule$")

if(MSVC)
	target_compile_options(GamesServer PRIVATE "/MP")
endif()

install(TARGETS GamesServer
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Default server configuration
set(GAMES_SERVER_CONFIG "${CMAKE_SOURCE_DIR}/config/server.ini")
if(EXISTS "${GAMES_SERVER_CONFIG}")
    add_custom_command(TARGET GamesServer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GamesServer>/config"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${GAMES_SERVER_CONFIG}" "$<TARGET_FILE_DIR:GamesServer>/config/server.ini"
    )
    install(FILES "${GAMES_SERVER_CONFIG}"
        DESTINATION "${CMAKE_INSTALL_BINDIR}/config"
    )
endif()

# Public server certificate (server.key is secret and is NEVER copied or installed by CMake)
set(GAMES_SERVER_CERT "${CMAKE_SOURCE_DIR}/config/server.crt")
if(EXISTS "${GAMES_SERVER_CERT}")
    add_custom_command(TARGET GamesServer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GamesServer>/config"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${GAMES_SERVER_CERT}" "$<TARGET_FILE_DIR:GamesServer>/config/server.crt"
    )
    install(FILES "${GAMES_SERVER_CERT}"
        DESTINATION "${CMAKE_INSTALL_BINDIR}/config"
    )
else()
    message(STATUS "TLS server certificate not found at ${GAMES_SERVER_CERT} (run Networking/tools/generate_certificates.ps1 or .sh to create it)")
endif()
