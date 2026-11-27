set(GAMECORE_HEADERS
	"include/GameCore/BinaryIO.hpp"
	"include/GameCore/BitUtility.hpp"
	"include/GameCore/GameCatalog.hpp"
	"include/GameCore/IGame.hpp"
	"include/GameCore/Perspective.hpp"
	"include/GameCore/Result.hpp"
	"include/GameCore/TicTacToe/GameLogic.hpp"
	"include/GameCore/TicTacToe/MiniMaxAi.hpp"
	"include/GameCore/TicTacToe/TicTacToeGame.hpp"
	"include/GameCore/ConnectFour/GameLogic.hpp"
	"include/GameCore/ConnectFour/NegaMaxAi.hpp"
	"include/GameCore/ConnectFour/ConnectFourGame.hpp"
)

set(GAMECORE_SOURCES
	"src/BitUtility.cpp"
	"src/GameCatalog.cpp"
	"src/Result.cpp"
	"src/TicTacToe/GameLogic.cpp"
	"src/TicTacToe/MiniMaxAi.cpp"
	"src/TicTacToe/TicTacToeGame.cpp"
	"src/ConnectFour/GameLogic.cpp"
	"src/ConnectFour/NegaMaxAi.cpp"
	"src/ConnectFour/ConnectFourGame.cpp"
)

add_library(GameCore STATIC ${GAMECORE_SOURCES} ${GAMECORE_HEADERS})
target_include_directories(GameCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(GameCore PUBLIC cxx_std_17)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${GAMECORE_HEADERS} ${GAMECORE_SOURCES})

if(GAMES_BUILD_TESTS)
	add_executable(GameCoreTest
		"tests/main.cpp"
		"tests/BinaryIOTests.cpp"
		"tests/TicTacToeTests.cpp"
		"tests/ConnectFourTests.cpp"
		"tests/CatalogTests.cpp"
	)
	target_link_libraries(GameCoreTest PRIVATE GameCore doctest::doctest)
	set_target_properties(GameCoreTest PROPERTIES FOLDER "Tests")
	doctest_discover_tests(GameCoreTest TEST_PREFIX "GameCore.")
endif()
