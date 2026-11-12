cmake_minimum_required(VERSION 3.16)
project(AudioEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Coloured compiler diagnostics even when the generator pipes compiler output
# (Ninja does). Needs CMake 3.24+; ignored by older versions.
set(CMAKE_COLOR_DIAGNOSTICS ON)

# All sources and headers under src/ and ext/, recursively.
# CONFIGURE_DEPENDS re-globs on build so new files are picked up automatically.
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/*.cpp"
)
file(GLOB_RECURSE ENGINE_HEADERS CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/*.hpp"
    "${CMAKE_SOURCE_DIR}/src/*.h"
    "${CMAKE_SOURCE_DIR}/ext/*.hpp"
    "${CMAKE_SOURCE_DIR}/ext/*.h"
)

add_executable(AudioEngine ${ENGINE_SOURCES} ${ENGINE_HEADERS})

# Every directory that contains a header becomes an include directory,
# so headers can be included by bare name or by path relative to src/ or ext/.
set(ENGINE_INCLUDE_DIRS "${CMAKE_SOURCE_DIR}/src" "${CMAKE_SOURCE_DIR}/ext")
foreach(header ${ENGINE_HEADERS})
    get_filename_component(dir "${header}" DIRECTORY)
    list(APPEND ENGINE_INCLUDE_DIRS "${dir}")
endforeach()
list(REMOVE_DUPLICATES ENGINE_INCLUDE_DIRS)
target_include_directories(AudioEngine PRIVATE ${ENGINE_INCLUDE_DIRS})

if(MSVC)
    target_compile_options(AudioEngine PRIVATE /W4)
else()
    target_compile_options(AudioEngine PRIVATE -Wall -Wextra)
endif()

# miniaudio's platform dependencies (none needed on Windows).
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(AudioEngine PRIVATE Threads::Threads ${CMAKE_DL_LIBS} m)
endif()
