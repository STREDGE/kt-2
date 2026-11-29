cmake_minimum_required(VERSION 3.22.1)
project(realm C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../../../..)
file(GLOB CORE_SOURCES ${ROOT}/src/engine/*.cpp ${ROOT}/src/game/*.cpp)

add_library(native_app_glue STATIC ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)
target_include_directories(native_app_glue PUBLIC ${ANDROID_NDK}/sources/android/native_app_glue)

set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -u ANativeActivity_onCreate")

add_library(realm SHARED ${CORE_SOURCES} ${ROOT}/src/platform/android_main.cpp)
target_compile_options(realm PRIVATE -O2 -Wall -Wno-unused-parameter)
option(REALM_DEMO_BOW "New archers start with the double-shot bow" OFF)
if(REALM_DEMO_BOW)
  target_compile_definitions(realm PRIVATE REALM_DEMO_BOW)
endif()
option(REALM_DEV "Developer panel (DEV button in game)" OFF)
if(REALM_DEV)
  target_compile_definitions(realm PRIVATE REALM_DEV)
endif()
target_link_libraries(realm native_app_glue android log EGL GLESv3 aaudio m)
