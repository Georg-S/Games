cmake_minimum_required (VERSION 3.8)
project(Games)
set(CMAKE_CXX_STANDARD 17)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${PROJECT_SOURCE_DIR}")

if	(WIN32)
    list(APPEND CMAKE_PREFIX_PATH $ENV{QT_MSVC_64})
	include(windeployqt)
endif(WIN32)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

set(CMAKE_AUTOUIC_SEARCH_PATHS "include")
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set (HEADERS	"include/mainwindow.ui"
				"include/MainWindow.hpp")

set(SOURCES "src/main.cpp"
			"src/MainWindow.cpp")
			
source_group("\\Header Files" FILES ${HEADERS})
source_group("\\Source Files" FILES ${SOURCES})
# Put all other files via regex into the "Other" folder, mainly so that the solution doesn't get cluttered by Qt generated files
source_group("Other" REGULAR_EXPRESSION "\\.h$|\\.cpp$|\\.stamp$|\\.rule$")

add_executable(Games ${SOURCES} ${HEADERS})
target_include_directories(Games PUBLIC include)
target_link_libraries(Games PRIVATE Qt6::Widgets)
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Games)

if	(MSVC)
	target_compile_options(Games PRIVATE "/MP")
	windeployqt(Games)
endif (MSVC)
