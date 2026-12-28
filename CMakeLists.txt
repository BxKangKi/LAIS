cmake_minimum_required(VERSION 3.16)
project(LAIS VERSION 3.9.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Threads REQUIRED)

set(LAIS_SOURCES
    src/common.cpp
    src/telemetry.cpp
    src/python_runtime.cpp
    src/coordinator.cpp
    src/local_bridge.cpp
    src/engine_manager.cpp
    src/main.cpp
    src/line_editor.cpp
)

if(WIN32)
    list(APPEND LAIS_SOURCES src/win_desktop.cpp src/lais.rc)
else()
    list(APPEND LAIS_SOURCES src/linux_desktop.cpp)
endif()

add_executable(LAIS ${LAIS_SOURCES})

target_include_directories(LAIS PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

set_target_properties(LAIS PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/LAIS"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/LAIS"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/LAIS"
)

add_custom_command(TARGET LAIS POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:LAIS>/bin"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/lang" "$<TARGET_FILE_DIR:LAIS>/lang"
    COMMENT "Staging release layout: LAIS(.exe), bin/, and lang/"
)

if(MSVC)
    target_compile_options(LAIS PRIVATE /O2 /Oi /DNDEBUG /EHsc /utf-8 /MP /W3)
    target_link_options(LAIS PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /OPT:REF /OPT:ICF)
else()
    target_compile_options(LAIS PRIVATE
        -O3
        -DNDEBUG
        -fno-plt
        -Wall
        -Wextra
        -Wno-unused-result
    )
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(WEBKITGTK QUIET webkit2gtk-4.1)
        if(NOT WEBKITGTK_FOUND)
            pkg_check_modules(WEBKITGTK QUIET webkit2gtk-4.0)
        endif()
        if(WEBKITGTK_FOUND)
            target_compile_definitions(LAIS PRIVATE LAIS_HAS_WEBKITGTK=1)
            target_include_directories(LAIS PRIVATE ${WEBKITGTK_INCLUDE_DIRS})
            target_link_libraries(LAIS PRIVATE ${WEBKITGTK_LIBRARIES})
        endif()
    endif()
endif()

include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
if(ipo_supported)
    set_property(TARGET LAIS PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()

if(WIN32)
    target_link_libraries(LAIS PRIVATE
        Threads::Threads
        ws2_32 psapi advapi32 user32 gdi32 shell32 ole32 oleaut32 shlwapi dwmapi version
    )
else()
    target_link_libraries(LAIS PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
endif()

install(TARGETS LAIS RUNTIME DESTINATION LAIS)
install(DIRECTORY lang/ DESTINATION LAIS/lang)
install(CODE "file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/LAIS/bin\")")
