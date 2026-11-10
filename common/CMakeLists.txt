add_library(GamesCommon STATIC
    src/Protocol.cpp
)

target_include_directories(GamesCommon PUBLIC include)

target_compile_features(GamesCommon PUBLIC cxx_std_17)

target_link_libraries(GamesCommon PUBLIC Networking)

source_group("\\Header Files" FILES include/Protocol.hpp)
source_group("\\Source Files" FILES src/Protocol.cpp)
source_group("Other" REGULAR_EXPRESSION "\\.h$|\\.cpp$|\\.stamp$|\\.rule$")

install(TARGETS GamesCommon
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
