cmake_minimum_required(VERSION 3.21)
project(Games VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS_JSON ON)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(DEFINED ENV{QT_MSVC_64} AND NOT CMAKE_PREFIX_PATH)
    list(APPEND CMAKE_PREFIX_PATH "$ENV{QT_MSVC_64}")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()

set(CMAKE_AUTOUIC_SEARCH_PATHS "include")

set (HEADERS	"include/mainwindow.ui"
				"include/MainWindow.hpp")

set(SOURCES "src/main.cpp"
			"src/MainWindow.cpp")
			
source_group("\\Header Files" FILES ${HEADERS})
source_group("\\Source Files" FILES ${SOURCES})
# Put all other files via regex into the "Other" folder, mainly so that the solution doesn't get cluttered by Qt generated files
source_group("Other" REGULAR_EXPRESSION "\\.h$|\\.cpp$|\\.stamp$|\\.rule$")

qt_add_executable(Games ${SOURCES} ${HEADERS})
target_include_directories(Games PUBLIC include)
target_link_libraries(Games PRIVATE Qt6::Widgets)
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Games)

if(MSVC)
	target_compile_options(Games PRIVATE "/MP")
endif()

include(GNUInstallDirs)
install(TARGETS Games
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(WIN32 OR APPLE)
    qt_generate_deploy_app_script(
        TARGET Games
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT ${deploy_script})
endif()

