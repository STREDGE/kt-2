cmake_minimum_required(VERSION 3.16)
project(RealmMobile CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB CORE_SOURCES src/engine/*.cpp src/game/*.cpp)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
pkg_check_modules(GLES REQUIRED glesv2)

add_executable(realm ${CORE_SOURCES} src/platform/main_desktop.cpp)
target_include_directories(realm PRIVATE ${SDL2_INCLUDE_DIRS} ${GLES_INCLUDE_DIRS})
target_link_libraries(realm PRIVATE ${SDL2_LIBRARIES} ${GLES_LIBRARIES} pthread)
target_compile_options(realm PRIVATE -Wall -Wextra -Wno-unused-parameter)
