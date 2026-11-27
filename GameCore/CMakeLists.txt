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
	"include/GameCore/Chess/Board.hpp"
	"include/GameCore/Chess/ChessAi.hpp"
	"include/GameCore/Chess/ChessGame.hpp"
	"include/GameCore/Chess/GameLogic.hpp"
	"include/GameCore/Chess/Utility.hpp"
	"include/GameCore/Chess/Vec2D.hpp"
	"include/GameCore/Chess/Pieces/Piece.hpp"
	"include/GameCore/Chess/Pieces/Pieces.hpp"
)

set(GAMECORE_SOURCES
	"src/BinaryIO.cpp"
	"src/BitUtility.cpp"
	"src/GameCatalog.cpp"
	"src/Result.cpp"
	"src/TicTacToe/GameLogic.cpp"
	"src/TicTacToe/MiniMaxAi.cpp"
	"src/TicTacToe/TicTacToeGame.cpp"
	"src/ConnectFour/GameLogic.cpp"
	"src/ConnectFour/NegaMaxAi.cpp"
	"src/ConnectFour/ConnectFourGame.cpp"
	"src/Chess/Board.cpp"
	"src/Chess/ChessAi.cpp"
	"src/Chess/ChessGame.cpp"
	"src/Chess/GameLogic.cpp"
	"src/Chess/Pieces.cpp"
	"src/Chess/Utility.cpp"
	"src/Chess/Ai/BitBoard.h"
	"src/Chess/Ai/BitBoard.cpp"
	"src/Chess/Ai/ChessEngine.h"
	"src/Chess/Ai/ChessEngine.cpp"
	"src/Chess/Ai/MoveGenerator.h"
	"src/Chess/Ai/MoveGenerator.cpp"
	"src/Chess/Ai/NegamaxAI.h"
	"src/Chess/Ai/NegamaxAI.cpp"
	"src/Chess/Ai/Utility.h"
	"src/Chess/Ai/Utility.cpp"
	"src/Chess/Ai/ValueTables.h"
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
		"tests/ChessTests.cpp"
		"tests/CatalogTests.cpp"
	)
	target_link_libraries(GameCoreTest PRIVATE GameCore doctest::doctest)
	set_target_properties(GameCoreTest PROPERTIES FOLDER "Tests")
	doctest_discover_tests(GameCoreTest TEST_PREFIX "GameCore.")
endif()
