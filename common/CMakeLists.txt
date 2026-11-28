add_library(GamesCommon STATIC
    include/Protocol.hpp
    include/CommonUtility.hpp
    src/Protocol.cpp
    src/CommonUtility.cpp
)

target_include_directories(GamesCommon PUBLIC include)

target_compile_features(GamesCommon PUBLIC cxx_std_17)

target_link_libraries(GamesCommon PUBLIC Networking)

source_group("\\Header Files" FILES include/Protocol.hpp include/CommonUtility.hpp)
source_group("\\Source Files" FILES src/Protocol.cpp src/CommonUtility.cpp)
source_group("Other" REGULAR_EXPRESSION "\\.h$|\\.cpp$|\\.stamp$|\\.rule$")

install(TARGETS GamesCommon
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT Development
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT Development
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT Development
)
install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    COMPONENT Development
)

if(GAMES_BUILD_TESTS)
    add_executable(ProtocolTest
        tests/ProtocolTests.cpp
    )
    target_link_libraries(ProtocolTest PRIVATE GamesCommon doctest::doctest)
    set_target_properties(ProtocolTest PROPERTIES FOLDER "Tests")
    doctest_discover_tests(ProtocolTest TEST_PREFIX "Protocol.")
endif()
