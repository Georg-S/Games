if(DEFINED ENV{QT_MSVC_64} AND NOT CMAKE_PREFIX_PATH)
    list(APPEND CMAKE_PREFIX_PATH "$ENV{QT_MSVC_64}")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

set(CMAKE_AUTOUIC_SEARCH_PATHS "include")

qt_standard_project_setup()

set(CMAKE_AUTORCC ON)

set (HEADERS	"include/mainwindow.ui"
				"include/settingsdialog.ui"
				"include/MainWindow.hpp"
				"include/SettingsDialog.hpp"
				"include/Theme.hpp")

set(QT_FILES "include/mainwindow.ui"
			 "include/settingsdialog.ui"
			 "resources/resources.qrc")

set(SOURCES "src/main.cpp"
			"src/MainWindow.cpp"
			"src/SettingsDialog.cpp"
			"src/Theme.cpp"
			"resources/resources.qrc")
			
source_group("\\Header Files" FILES ${HEADERS})
source_group("\\Source Files" FILES ${SOURCES})
source_group("\\Qt Files" FILES ${QT_FILES})
# Put all other files via regex into the "Other" folder, mainly so that the solution doesn't get cluttered by Qt generated files
source_group("Other" REGULAR_EXPRESSION "\\.h$|\\.cpp$|\\.stamp$|\\.rule$")

qt_add_executable(GamesClient ${SOURCES} ${HEADERS} ${QT_FILES})
target_include_directories(GamesClient PUBLIC include)
target_link_libraries(GamesClient PRIVATE Qt6::Widgets GamesCommon)

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT GamesClient)

if(MSVC)
	target_compile_options(GamesClient PRIVATE "/MP")
endif()

# Needed for the qt deploy
install(TARGETS GamesClient
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(WIN32 OR APPLE)
    qt_generate_deploy_app_script(
        TARGET GamesClient
        OUTPUT_SCRIPT deploy_client_script
        NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT ${deploy_client_script})
endif()
