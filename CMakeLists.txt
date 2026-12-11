# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.24)
project(PandaManager VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)

# ── Qt6 (cross-platform) ────────────────────────────────────────────────────
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Multimedia MultimediaWidgets)

# ── Optional KF6::WindowSystem (Linux blur behind window effect) ──────────────
set(HAVE_KF6_WINDOWSYSTEM OFF)
if(UNIX AND NOT APPLE)
    find_package(ECM QUIET)
    if(ECM_FOUND)
        list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
    endif()
    find_package(KF6 QUIET COMPONENTS WindowSystem)
    if(TARGET KF6::WindowSystem)
        set(HAVE_KF6_WINDOWSYSTEM ON)
    endif()
elseif(WIN32 OR APPLE)
    find_package(ECM QUIET)
    if(ECM_FOUND)
        list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
    endif()
    find_package(KF6 QUIET COMPONENTS WindowSystem)
    if(TARGET KF6::WindowSystem)
        set(HAVE_KF6_WINDOWSYSTEM ON)
    endif()
endif()

message(STATUS "KF6::WindowSystem support: ${HAVE_KF6_WINDOWSYSTEM}")

# ── Opzioni build ────────────────────────────────────────────────────────────
option(ENABLE_SANITIZERS "Enable ASan + UBSan" OFF)

# ── Flags di compilazione — condizionali per compilatore ────────────────────
if(NOT MSVC)
    add_compile_options(
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion
        -Wformat=2 -Wnull-dereference -Wdouble-promotion
        -fPIE -fstack-protector-strong
    )
    add_link_options(-pie)
    if(UNIX AND NOT APPLE)
        add_link_options(-Wl,-z,relro,-z,now)
    endif()
    if(ENABLE_SANITIZERS)
        add_compile_options(-fsanitize=address,undefined)
        add_link_options(-fsanitize=address,undefined)
    endif()
else()
    add_compile_options(/W4 /WX- /permissive- /sdl /GS)
    if(ENABLE_SANITIZERS)
        add_compile_options(/fsanitize=address)
    endif()
endif()

if(NOT MSVC)
    add_compile_definitions(_FORTIFY_SOURCE=3)
endif()

# ── Resources ────────────────────────────────────────────────────────────────
qt6_add_resources(QRC_SOURCES assets/resources.qrc)

# ── Sorgenti comuni (cross-platform, zero external libs) ─────────────────────
set(COMMON_SOURCES
    src/main.cpp
    src/TranslationManager.cpp
    include/TranslationManager.hpp
    src/LiquidGlassStyle.cpp
    include/LiquidGlassStyle.hpp
    src/SafeFileOps.cpp
    include/SafeFileOps.hpp
    src/FastSearchEngine.cpp
    include/FastSearchEngine.hpp
    src/McpServer.cpp
    include/McpServer.hpp
    src/MediaStudioDialog.cpp
    include/MediaStudioDialog.hpp
    src/SettingsWindow.cpp
    include/SettingsWindow.hpp
    src/MediaPreviewEngine.cpp
    include/MediaPreviewEngine.hpp
    src/NativeMediaReader.cpp
    include/NativeMediaReader.hpp
    src/AdaptiveCloudManager.cpp
    include/AdaptiveCloudManager.hpp
    src/TransferQueue.cpp
    include/TransferQueue.hpp
    src/AuditLog.cpp
    include/AuditLog.hpp
    src/SecureDelete.cpp
    include/SecureDelete.hpp
    src/ChecksumVerifier.cpp
    include/ChecksumVerifier.hpp
    ${QRC_SOURCES}
)

if(APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS deployment version")
endif()

add_executable(pandamanager
    ${COMMON_SOURCES}
)

if(WIN32)
    set_target_properties(pandamanager PROPERTIES WIN32_EXECUTABLE TRUE)
elseif(APPLE)
    set_target_properties(pandamanager PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "PandaManager"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "org.cachyos.PandaManager"
    )
endif()

# ── Define per feature detection runtime ─────────────────────────────────────
if(UNIX AND NOT APPLE)
    target_compile_definitions(pandamanager PRIVATE PLATFORM_LINUX=1)
elseif(APPLE)
    target_compile_definitions(pandamanager PRIVATE PLATFORM_MACOS=1)
elseif(WIN32)
    target_compile_definitions(pandamanager PRIVATE PLATFORM_WINDOWS=1)
endif()

# ── Include dirs ─────────────────────────────────────────────────────────────
target_include_directories(pandamanager PRIVATE
    include
)

# ── Link Qt6 ─────────────────────────────────────────────────────────────────
target_link_libraries(pandamanager PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets
)

# ── Optional KF6::WindowSystem ───────────────────────────────────────────────
if(TARGET KF6::WindowSystem)
    target_compile_definitions(pandamanager PRIVATE HAVE_KF6_WINDOWSYSTEM=1)
    target_link_libraries(pandamanager PRIVATE KF6::WindowSystem)
endif()

# ── LTO / IPO in Release ─────────────────────────────────────────────────────
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT IPO_SUPPORTED OUTPUT IPO_ERROR)
    if(IPO_SUPPORTED)
        set_property(TARGET pandamanager PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
    endif()
endif()

# ── Link piattaforma-specifica ────────────────────────────────────────────────
if(APPLE)
    target_link_libraries(pandamanager PRIVATE
        "-framework Foundation"
    )
endif()
if(WIN32)
    target_link_libraries(pandamanager PRIVATE dwmapi)
endif()

# ── Install ──────────────────────────────────────────────────────────────────
install(TARGETS pandamanager DESTINATION bin)
if(UNIX AND NOT APPLE)
    install(FILES pandamanager.desktop
            DESTINATION share/applications
            RENAME org.cachyos.PandaManager.desktop)
    install(FILES assets/panda_icon.svg
            DESTINATION share/icons/hicolor/scalable/apps
            RENAME org.cachyos.PandaManager.svg)
    install(FILES assets/panda_icon.png
            DESTINATION share/icons/hicolor/256x256/apps
            RENAME org.cachyos.PandaManager.png)
    install(FILES assets/org.cachyos.PandaManager.appdata.xml
            DESTINATION share/metainfo
            RENAME org.cachyos.PandaManager.metainfo.xml)
    install(FILES LICENSE
            DESTINATION share/licenses/pandamanager)
endif()

# ── Tests ────────────────────────────────────────────────────────────────────
enable_testing()
add_subdirectory(tests)

# ── Documentazione ───────────────────────────────────────────────────────────
if(UNIX AND NOT APPLE)
    install(FILES docs/man/pandamanager.1
            DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
endif()

find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
    add_custom_target(docs
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_SOURCE_DIR}/Doxyfile
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Generazione documentazione Doxygen"
        VERBATIM)
endif()
