cmake_minimum_required(VERSION 3.14)
project(LostOnLogosPlugin LANGUAGES CXX)

if(DEFINED ENV{LOGOS_MODULE_BUILDER_ROOT})
    include($ENV{LOGOS_MODULE_BUILDER_ROOT}/cmake/LogosModule.cmake)
else()
    message(FATAL_ERROR "LogosModule.cmake not found. Set LOGOS_MODULE_BUILDER_ROOT.")
endif()

# Name and version come from metadata.json only.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/metadata.json" METADATA_JSON)
string(JSON MODULE_NAME GET "${METADATA_JSON}" name)
string(JSON MODULE_VERSION GET "${METADATA_JSON}" version)

add_subdirectory(lib/lol_core)

logos_module(
    NAME ${MODULE_NAME}
    REP_FILE src/lost_on_logos.rep
    SOURCES
        src/lost_on_logos_backend.h
        src/lost_on_logos_backend.cpp
    INCLUDE_DIRS
        src
    LINK_LIBRARIES
        lol_core
)

find_package(Qt6 REQUIRED COMPONENTS Network Gui)
target_link_libraries(${MODULE_NAME}_module_plugin PRIVATE Qt6::Network Qt6::Gui)
# The photo lists travel inside the plugin.
file(GLOB PHOTO_LISTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/photos/*.json)
qt_add_resources(${MODULE_NAME}_module_plugin photo_lists PREFIX /photos BASE src/photos FILES ${PHOTO_LISTS})
# And so do the shapes behind the guess map.
file(GLOB OUTLINES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/outlines/*.json)
qt_add_resources(${MODULE_NAME}_module_plugin outlines PREFIX /outlines BASE src/outlines FILES ${OUTLINES})
target_compile_definitions(${MODULE_NAME}_module_plugin PRIVATE
    LOST_ON_LOGOS_VERSION="${MODULE_VERSION}")
