# Qt-free server application. Deliberately no Qt here.
add_executable(GamesServer
    src/main.cpp
)

target_link_libraries(GamesServer PRIVATE GamesCommon)

target_compile_features(GamesServer PRIVATE cxx_std_17)

source_group("\\Source Files" FILES src/main.cpp)
source_group("Other" REGULAR_EXPRESSION "\\.h$|\\.cpp$|\\.stamp$|\\.rule$")

if(MSVC)
	target_compile_options(GamesServer PRIVATE "/MP")
endif()

install(TARGETS GamesServer
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
