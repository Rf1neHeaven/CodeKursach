cmake_minimum_required(VERSION 3.20)
project(BookmakerAccounting LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(BOOKMAKER_FETCH_ARGON2 "Download and build Argon2 if it is not installed" ON)

find_package(unofficial-argon2 CONFIG QUIET)
if(TARGET unofficial::argon2::libargon2)
    set(BOOKMAKER_ARGON2_TARGET unofficial::argon2::libargon2)
else()
    find_path(ARGON2_INCLUDE_DIR argon2.h)
    find_library(ARGON2_LIBRARY NAMES argon2 libargon2)
    if(ARGON2_INCLUDE_DIR AND ARGON2_LIBRARY)
        add_library(bookmaker_argon2 INTERFACE)
        target_include_directories(bookmaker_argon2 INTERFACE ${ARGON2_INCLUDE_DIR})
        target_link_libraries(bookmaker_argon2 INTERFACE ${ARGON2_LIBRARY})
        set(BOOKMAKER_ARGON2_TARGET bookmaker_argon2)
    elseif(BOOKMAKER_FETCH_ARGON2)
        message(STATUS "Argon2 is not installed: downloading the official sources")
        include(FetchContent)
        FetchContent_Declare(argon2_sources
            GIT_REPOSITORY https://github.com/P-H-C/phc-winner-argon2.git
            GIT_TAG 20190702
            SOURCE_SUBDIR no_cmake_here)
        FetchContent_MakeAvailable(argon2_sources)
        enable_language(C)
        find_package(Threads REQUIRED)
        add_library(bookmaker_argon2 STATIC
            ${argon2_sources_SOURCE_DIR}/src/argon2.c
            ${argon2_sources_SOURCE_DIR}/src/core.c
            ${argon2_sources_SOURCE_DIR}/src/blake2/blake2b.c
            ${argon2_sources_SOURCE_DIR}/src/thread.c
            ${argon2_sources_SOURCE_DIR}/src/encoding.c
            ${argon2_sources_SOURCE_DIR}/src/ref.c)
        target_include_directories(bookmaker_argon2
            PUBLIC ${argon2_sources_SOURCE_DIR}/include
            PRIVATE ${argon2_sources_SOURCE_DIR}/src)
        target_link_libraries(bookmaker_argon2 PUBLIC Threads::Threads)
        set_target_properties(bookmaker_argon2 PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
        set(BOOKMAKER_ARGON2_TARGET bookmaker_argon2)
    else()
        message(FATAL_ERROR
            "Argon2 not found. Install libargon2 (Ubuntu/Debian: libargon2-dev; macOS: brew install argon2; "
            "Windows: vcpkg install argon2), pass -DARGON2_INCLUDE_DIR=... -DARGON2_LIBRARY=..., "
            "or enable -DBOOKMAKER_FETCH_ARGON2=ON.")
    endif()
endif()

add_library(bookmaker_core STATIC
    src/support.cpp
    src/models.cpp
    src/datetime.cpp
    src/storage.cpp
    src/betting_system.cpp
    src/data_validator.cpp
    src/event_viewer.cpp
    src/report_viewer.cpp
)
target_include_directories(bookmaker_core PUBLIC include)
target_link_libraries(bookmaker_core PUBLIC ${BOOKMAKER_ARGON2_TARGET})
if(MSVC)
    target_compile_options(bookmaker_core PUBLIC /utf-8 /W4 /permissive-)
else()
    target_compile_options(bookmaker_core PUBLIC -Wall -Wextra -Wpedantic -Wconversion)
endif()

add_executable(bookmaker src/main.cpp)
target_link_libraries(bookmaker PRIVATE bookmaker_core)
if(MINGW)
    target_link_options(bookmaker PRIVATE -static)
endif()
