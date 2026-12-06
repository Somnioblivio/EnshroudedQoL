cmake_minimum_required(VERSION 3.24)
project(EnshroudedQoL LANGUAGES C CXX ASM_MASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

if(NOT MSVC)
    message(FATAL_ERROR "EnshroudedQoL targets Windows x64 MSVC.")
endif()

# Link MSVC runtime statically so powrprof.dll has no VCRUNTIME140/MSVCP140 dependency.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_compile_definitions(
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
)

# MinHook (static library)
add_library(minhook STATIC
    third_party/minhook/src/buffer.c
    third_party/minhook/src/hook.c
    third_party/minhook/src/trampoline.c
    third_party/minhook/src/hde/hde64.c
)
target_include_directories(minhook PUBLIC third_party/minhook/include)
target_compile_options(minhook PRIVATE /W2)

# Core reusable library
add_library(eqol_core STATIC
    core/log.cpp
    core/config.cpp
    core/scanner.cpp
    core/hooks.cpp
    core/input.cpp
    core/ecs.cpp
    core/module_registry.cpp
)
target_include_directories(eqol_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(eqol_core PUBLIC minhook)
target_compile_options(eqol_core PRIVATE /W4 /EHsc /utf-8)

# Feature modules
add_library(eqol_slot_lock STATIC
    modules/slot_lock/slot_store.cpp
    modules/slot_lock/game_inventory.cpp
    modules/slot_lock/slot_hooks.cpp
    modules/slot_lock/slot_lock_module.cpp
)
target_include_directories(eqol_slot_lock PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(eqol_slot_lock PUBLIC eqol_core)
target_compile_options(eqol_slot_lock PRIVATE /W4 /EHsc /utf-8)

# Standalone proxy DLL: powrprof.dll
add_library(powrprof SHARED
    core/proxy/powrprof_proxy.cpp
    core/proxy/powrprof_stubs.asm
    core/proxy/powrprof_proxy.def
    core/proxy/powrprof_proxy.rc
)
set_target_properties(powrprof PROPERTIES
    OUTPUT_NAME "powrprof"
    PREFIX ""
)
target_include_directories(powrprof PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(powrprof PRIVATE eqol_core eqol_slot_lock shell32 user32)
target_compile_options(powrprof PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /EHsc /utf-8>)
