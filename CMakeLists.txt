cmake_minimum_required(VERSION 3.24)
project(HandToss VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(CommonLibSSE
    GIT_REPOSITORY https://github.com/alandtse/CommonLibSSE-NG
    GIT_TAG v13.1.0)
FetchContent_MakeAvailable(CommonLibSSE)
include(${commonlibsse_SOURCE_DIR}/cmake/CommonLibSSE.cmake)

# Header for the in-game settings menu (MIT licensed, fixed version)
file(DOWNLOAD
    https://raw.githubusercontent.com/QTR-Modding/SKSE-Menu-Framework-3-Example/aa8effa0fea681d89633541991072c7d4bbe6b93/include/SKSEMenuFramework.h
    ${CMAKE_BINARY_DIR}/smf/SKSEMenuFramework.h
    TLS_VERIFY ON STATUS smf_status)
list(GET smf_status 0 smf_code)
if(NOT smf_code EQUAL 0)
    message(FATAL_ERROR "Could not download SKSEMenuFramework.h: ${smf_status}")
endif()

add_commonlibsse_plugin(${PROJECT_NAME} SOURCES src/main.cpp src/menu.cpp src/poison.cpp)
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_BINARY_DIR}/smf)

target_precompile_headers(${PROJECT_NAME} PRIVATE src/pch.h)

find_package(minhook CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PUBLIC minhook::minhook)
