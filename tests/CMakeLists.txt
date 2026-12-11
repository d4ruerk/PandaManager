# SPDX-License-Identifier: GPL-3.0-or-later
# PandaManager v1.0.0 — Test suite CMake (pure Qt6)
cmake_minimum_required(VERSION 3.24)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Test)

# ── Test 1: Core, Media & Adaptive Cloud unit tests ───────────────────────────
add_executable(test_pandamanager
    test_pandamanager.cpp
    ../src/NativeMediaReader.cpp    ../include/NativeMediaReader.hpp
    ../src/MediaPreviewEngine.cpp   ../include/MediaPreviewEngine.hpp
    ../src/AdaptiveCloudManager.cpp ../include/AdaptiveCloudManager.hpp
    ../src/TransferQueue.cpp        ../include/TransferQueue.hpp
    ../src/SafeFileOps.cpp          ../include/SafeFileOps.hpp
)
target_include_directories(test_pandamanager PRIVATE ../include)
target_link_libraries(test_pandamanager
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Test
)
add_test(NAME PandaManagerUnitTests COMMAND test_pandamanager)

# ── Test 2: UI, Search, MCP & Drag-Drop tests ─────────────────────────────────
add_executable(test_ui
    test_ui.cpp
    ../src/TranslationManager.cpp
    ../include/TranslationManager.hpp
    ../src/LiquidGlassStyle.cpp
    ../include/LiquidGlassStyle.hpp
    ../src/SafeFileOps.cpp
    ../include/SafeFileOps.hpp
    ../src/FastSearchEngine.cpp
    ../include/FastSearchEngine.hpp
    ../src/McpServer.cpp
    ../include/McpServer.hpp
    ../src/AdaptiveCloudManager.cpp
    ../include/AdaptiveCloudManager.hpp
)
target_include_directories(test_ui PRIVATE ../include)
target_link_libraries(test_ui
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Test
)
if(TARGET KF6::WindowSystem)
    target_compile_definitions(test_ui PRIVATE HAVE_KF6_WINDOWSYSTEM=1)
    target_link_libraries(test_ui KF6::WindowSystem)
endif()
add_test(NAME PandaManagerUITests COMMAND test_ui)

# ── Coverage ──────────────────────────────────────────────────────────────────
if(ENABLE_COVERAGE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
        foreach(t test_pandamanager test_ui)
            target_compile_options(${t} PRIVATE --coverage -O0 -g)
            target_link_options(${t}    PRIVATE --coverage)
        endforeach()
        message(STATUS "Coverage: gcov enabled (GCC)")
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        foreach(t test_pandamanager test_ui)
            target_compile_options(${t} PRIVATE -fprofile-instr-generate -fcoverage-mapping -O0 -g)
            target_link_options(${t}    PRIVATE -fprofile-instr-generate)
        endforeach()
        message(STATUS "Coverage: llvm-cov enabled (Clang)")
    endif()
endif()
