cmake_minimum_required(VERSION 3.16)
project(lost_on_logos_app_test LANGUAGES CXX)

# Runs the real backend and the real view outside Basecamp, against the real
# osm library (scripts/test-app.sh). stubs/ stands in for the generated SDK.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick Network RemoteObjects)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
add_subdirectory(${ROOT}/lib/lol_core lol_core)

add_executable(app_test main.cpp ${ROOT}/src/lost_on_logos_backend.cpp ${ROOT}/src/lost_on_logos_backend.h)
qt6_add_repc_sources(app_test ${ROOT}/src/lost_on_logos.rep)
target_include_directories(app_test PRIVATE stubs ${ROOT}/src ${CMAKE_CURRENT_BINARY_DIR})
target_compile_options(app_test PRIVATE -Wall -Wextra)
target_compile_definitions(app_test PRIVATE QML_DIR="${ROOT}/src/qml")
target_link_libraries(app_test PRIVATE lol_core Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network Qt6::RemoteObjects ${CMAKE_DL_LIBS})
