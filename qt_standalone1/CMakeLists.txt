cmake_minimum_required (VERSION 3.28.3)
project (
  qt_standalone1
  VERSION 1.0.0
  LANGUAGES CXX
)

if (PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR )
  message ( FATAL_ERROR
    "In-source builds not allowed. Please make a new directory (called a build directory) and run CMake from there."
  )
endif ()

include (../cmake/CPM.cmake)


# qt6 : uic change "*.ui" to "ui_*.h"

set (CMAKE_AUTOUIC ON)

# qt6 : qt moc system dealing Q_OBJECT class

set (CMAKE_AUTOMOC ON)

# qt6 : resource compiler "*.qrc". package resource into binary

set (CMAKE_AUTORCC ON)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_EXPORT_COMPILE_COMMANDS ON)

# For c++ module

# set (CMAKE_CXX_SCAN_FOR_MODULES ON)

# include (cmake/CPM.cmake) cpmaddpackage
# ("gh:TheLartians/PackageProject.cmake@1.8.0")

option (dots_and_boxes_INSTALLED_VERSION "Use installed package or use source code" OFF)

if (dots_and_boxes_INSTALLED_VERSION)
  # "find_package" for using compiled package
  # CONFIG for finding helloConfig.cmake Not finding FindHello.cmake
  # REQUIRED for jump error when not found
  # list(APPEND CMAKE_PREFIX_PATH "/PATH") for simple path
  find_package (
    #hello CONFIG REQUIRED PATHS ${CMAKE_CURRENT_SOURCE_DIR}/../install/project
    dots_and_boxes CONFIG REQUIRED
  )
else ()
  # "CPMAddPackage" for adding source code
  CPMAddPackage(
    NAME dots_and_boxes
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../dots_and_boxes
  )
cpmaddpackage(
  NAME nlohmann_json
  VERSION 3.11.2
  GITHUB_REPOSITORY nlohmann/json
)

endif ()


# c++ header
file (
  GLOB_RECURSE
  headers
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp"
)
# c++ sources
file (
  GLOB_RECURSE
  sources
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cu"
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.hpp"
)
# c++ modules
file (
  GLOB_RECURSE
  modules
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cppm"
  "${CMAKE_CURRENT_SOURCE_DIR}/source/*.ixx"
)
# qt6
find_package (Qt6 REQUIRED COMPONENTS Core Widgets)
message("${sources}")

add_executable (${PROJECT_NAME} ${sources})

# add_library ( ${PROJECT_NAME} ${sources} # PUBLIC FILE_SET # CXX_MODULES FILES
# # c++ module )

# MSVC-CXX for PROJ
target_compile_options (
  ${PROJECT_NAME} PUBLIC "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/permissive->"
)

# headers for PROJ
target_include_directories (
  ${PROJECT_NAME} PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                         $<INSTALL_INTERFACE:include>
                         ${nlohmann_json_SOURCE_DIR}/include
)

# qt lib for PROJ
target_link_libraries (${PROJECT_NAME} PUBLIC Qt6::Core Qt6::Widgets dots_and_boxes::dots_and_boxes)

string (TOLOWER ${PROJECT_NAME}/version.h VERSION_HEADER_LOCATION)

install (
  TARGETS ${PROJECT_NAME}
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install (FILES ${headers} DESTINATION include)

 #packageproject ( NAME ${PROJECT_NAME} VERSION ${PROJECT_VERSION} NAMESPACE
 #${PROJECT_NAME} BINARY_DIR ${PROJECT_BINARY_DIR} INCLUDE_DIR
 #${PROJECT_SOURCE_DIR}/include INCLUDE_DESTINATION
 #include/${PROJECT_NAME}-${PROJECT_VERSION} VERSION_HEADER
 #"${VERSION_HEADER_LOCATION}" COMPATIBILITY SameMajorVersion )

