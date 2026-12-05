if(DEFINED ENV{QT_MSVC_64} AND NOT CMAKE_PREFIX_PATH)
    list(APPEND CMAKE_PREFIX_PATH "$ENV{QT_MSVC_64}")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Multimedia)

set(CMAKE_AUTOUIC_SEARCH_PATHS "include")

qt_standard_project_setup()

set(CMAKE_AUTORCC ON)

set (HEADERS	"include/gamewindow.ui"
				"include/mainwindow.ui"
				"include/settingsdialog.ui"
				"include/statisticsdialog.ui"
				"include/ChangePasswordDialog.hpp"
				"include/CreateRoomDialog.hpp"
				"include/LobbyModel.hpp"
				"include/LoginDialog.hpp"
				"include/MainWindow.hpp"
				"include/NetworkClient.hpp"
				"include/SettingsDialog.hpp"
				"include/StatisticsDialog.hpp"
				"include/Theme.hpp"
				"include/game/GameWindow.hpp"
				"include/games/ChessView.hpp"
				"include/games/ConnectFourView.hpp"
				"include/games/GameView.hpp"
				"include/games/GameViewFactory.hpp"
				"include/games/TicTacToeView.hpp")

set(QT_FILES "include/gamewindow.ui"
			 "include/mainwindow.ui"
			 "include/settingsdialog.ui"
			 "include/statisticsdialog.ui"
			 "resources/resources.qrc")

set(SOURCES "src/main.cpp"
			"src/ChangePasswordDialog.cpp"
			"src/CreateRoomDialog.cpp"
			"src/LobbyModel.cpp"
			"src/LoginDialog.cpp"
			"src/MainWindow.cpp"
			"src/NetworkClient.cpp"
			"src/SettingsDialog.cpp"
			"src/StatisticsDialog.cpp"
			"src/Theme.cpp"
			"src/game/GameWindow.cpp"
			"src/games/ChessView.cpp"
			"src/games/ConnectFourView.cpp"
			"src/games/GameView.cpp"
			"src/games/GameViewFactory.cpp"
			"src/games/TicTacToeView.cpp"
			"resources/resources.qrc")

if(WIN32)
	list(APPEND SOURCES "resources/app_icon.rc")
endif()
			
source_group("\\Header Files" FILES ${HEADERS})
source_group("\\Source Files" FILES ${SOURCES})
source_group("\\Qt Files" FILES ${QT_FILES})
# Put all other files via regex into the "Other" folder, mainly so that the solution doesn't get cluttered by Qt generated files
source_group("Other" REGULAR_EXPRESSION "\\.h$|\\.cpp$|\\.stamp$|\\.rule$")

qt_add_executable(GamesClient ${SOURCES} ${HEADERS} ${QT_FILES})
set_target_properties(GamesClient PROPERTIES
    WIN32_EXECUTABLE TRUE
)
target_include_directories(GamesClient PUBLIC include)
target_link_libraries(GamesClient PRIVATE Qt6::Widgets Qt6::Multimedia GamesCommon GameCore)

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT GamesClient)

if(MSVC)
	target_compile_options(GamesClient PRIVATE "/MP")
	set_target_properties(GamesClient PROPERTIES
		VS_DEBUGGER_ENVIRONMENT "PATH=$<TARGET_FILE_DIR:Qt6::Core>;%PATH%"
	)
endif()

# Install as standalone "Client" component (works on Windows, Linux, and macOS)
install(TARGETS GamesClient
    BUNDLE DESTINATION . COMPONENT Client
    RUNTIME DESTINATION . COMPONENT Client
)

# Public CA certificate shipped with the client so it can verify the server
set(GAMES_CA_CERT "${CMAKE_SOURCE_DIR}/config/ca.crt")
install(FILES "${GAMES_CA_CERT}"
    DESTINATION "config"
    COMPONENT Client
    OPTIONAL
)
if(EXISTS "${GAMES_CA_CERT}")
    add_custom_command(TARGET GamesClient POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:GamesClient>/config"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${GAMES_CA_CERT}" "$<TARGET_FILE_DIR:GamesClient>/config/ca.crt"
    )
else()
    message(STATUS "TLS CA certificate not found at ${GAMES_CA_CERT} (run Networking/tools/generate_certificates.ps1 or .sh to create it)")
endif()

# Deploy Qt runtime next to the executable at the package root (no extra bin/ subfolder)
qt_generate_deploy_app_script(
    TARGET GamesClient
    OUTPUT_SCRIPT deploy_client_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(CODE "set(QT_DEPLOY_BIN_DIR \".\")" COMPONENT Client)
install(SCRIPT "${deploy_client_script}" COMPONENT Client)
