cmake_minimum_required(VERSION 3.20)
project(ExanimaHealMod LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(heal_spell SHARED src/heal_spell.cpp)
target_link_libraries(heal_spell PRIVATE psapi minhook)
target_include_directories(heal_spell PRIVATE third_party/minhook/include)
set_target_properties(heal_spell PROPERTIES PREFIX "" OUTPUT_NAME "heal_spell")

file(READ "${CMAKE_SOURCE_DIR}/VERSION" HEAL_MOD_VERSION)
string(STRIP "${HEAL_MOD_VERSION}" HEAL_MOD_VERSION)
if(NOT HEAL_MOD_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "ExanimaHealMod/VERSION must look like 0.0.1, got '${HEAL_MOD_VERSION}'")
endif()
target_compile_definitions(heal_spell PRIVATE HEAL_MOD_VERSION="${HEAL_MOD_VERSION}")

add_executable(heal_watcher src/heal_watcher.cpp)
target_link_libraries(heal_watcher PRIVATE psapi)

add_library(minhook STATIC
    third_party/minhook/src/buffer.c
    third_party/minhook/src/hook.c
    third_party/minhook/src/trampoline.c
    third_party/minhook/src/hde/hde64.c)
target_include_directories(minhook PUBLIC third_party/minhook/include)
target_compile_options(heal_spell PRIVATE /W4)
target_compile_options(heal_watcher PRIVATE /W4)

foreach(target heal_spell heal_watcher)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_SOURCE_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_SOURCE_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_SOURCE_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_SOURCE_DIR}/bin"
        LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_SOURCE_DIR}/bin"
        LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_SOURCE_DIR}/bin"
        LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_SOURCE_DIR}/bin"
        LIBRARY_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_SOURCE_DIR}/bin")
endforeach()

add_custom_command(TARGET heal_spell POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/config.json"
            "$<TARGET_FILE_DIR:heal_spell>/config.json")
