cmake_minimum_required(VERSION 3.20)

# Enable CMAKE_MSVC_RUNTIME_LIBRARY policy (CMP0091)
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()

project(bregonig_pcre2
    VERSION 1.3.0
    DESCRIPTION "bregonig.dll compatible PCRE2 wrapper DLL for Sakura Editor 2.4.3 (Unicode)"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Keep DLLs and executables in the same runtime output directory so
# dynamic-link builds load pcre2-16.dll from the same folder at runtime.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

option(BREGONIG_STATIC_PCRE2 "Statically link PCRE2 into bregonig.dll (standalone 1-file DLL)" OFF)
option(BREGONIG_USE_SYSTEM_PCRE2 "Use pre-installed / vcpkg PCRE2 instead of FetchContent" OFF)
option(BREGONIG_BUILD_TESTS "Build C++ unit tests" ON)
option(BREGONIG_BUILD_BENCHMARKS "Build C++ micro-benchmark executable" ON)
option(BREGONIG_ENABLE_LTCG "Enable MSVC Link-Time Code Generation (/GL /LTCG /OPT:REF /OPT:ICF) in Release builds" ON)
option(BREGONIG_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)
set(BREGONIG_PCRE2_TAG "pcre2-10.49" CACHE STRING "PCRE2 Git tag to fetch when BREGONIG_USE_SYSTEM_PCRE2=OFF")

# Default to static MSVC CRT (/MT) when building with FetchContent so the DLL works
# on clean Windows systems without VC++ Redistributable (VCRUNTIME140.dll).
if(BREGONIG_USE_SYSTEM_PCRE2)
    set(_default_static_crt OFF)
else()
    set(_default_static_crt ON)
endif()
option(BREGONIG_STATIC_CRT "Link MSVC static runtime (/MT) to eliminate VCRUNTIME140.dll dependency" ${_default_static_crt})

if(MSVC AND BREGONIG_STATIC_CRT)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------------------
# PCRE2 (16-bit): dynamic link (pcre2-16.dll) OR static link (standalone DLL)
# ---------------------------------------------------------------------------
if(BREGONIG_USE_SYSTEM_PCRE2)
    find_package(PCRE2 CONFIG QUIET COMPONENTS 16BIT)
    if(TARGET PCRE2::16BIT)
        set(BREGONIG_PCRE2_TARGET PCRE2::16BIT)
    else()
        find_path(PCRE2_INCLUDE_DIR NAMES pcre2.h REQUIRED)
        find_library(PCRE2_16_LIBRARY NAMES pcre2-16 REQUIRED)
        if(BREGONIG_STATIC_PCRE2)
            add_library(bregonig_pcre2_sys STATIC IMPORTED)
            set_target_properties(bregonig_pcre2_sys PROPERTIES
                IMPORTED_LOCATION "${PCRE2_16_LIBRARY}"
                INTERFACE_INCLUDE_DIRECTORIES "${PCRE2_INCLUDE_DIR}"
            )
        else()
            add_library(bregonig_pcre2_sys SHARED IMPORTED)
            set_target_properties(bregonig_pcre2_sys PROPERTIES
                IMPORTED_LOCATION "${PCRE2_16_LIBRARY}"
                INTERFACE_INCLUDE_DIRECTORIES "${PCRE2_INCLUDE_DIR}"
            )
            if(WIN32)
                set_target_properties(bregonig_pcre2_sys PROPERTIES
                    IMPORTED_IMPLIB "${PCRE2_16_LIBRARY}"
                )
            endif()
        endif()
        set(BREGONIG_PCRE2_TARGET bregonig_pcre2_sys)
    endif()
else()
    include(FetchContent)

    if(BREGONIG_STATIC_PCRE2)
        set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries" FORCE)
        set(BUILD_STATIC_LIBS ON CACHE BOOL "Build static libraries" FORCE)
        set(PCRE2_STATIC_PIC ON CACHE BOOL "Build PCRE2 static libs with PIC" FORCE)
    else()
        # Force dynamic library build of pcre2-16.dll so it can be replaced independently
        set(BUILD_SHARED_LIBS ON CACHE BOOL "Build shared libraries" FORCE)
        set(BUILD_STATIC_LIBS OFF CACHE BOOL "Disable static libraries" FORCE)
    endif()

    set(PCRE2_BUILD_PCRE2_8 OFF CACHE BOOL "" FORCE)
    set(PCRE2_BUILD_PCRE2_16 ON CACHE BOOL "" FORCE)
    set(PCRE2_BUILD_PCRE2_32 OFF CACHE BOOL "" FORCE)
    set(PCRE2_SUPPORT_JIT ON CACHE BOOL "" FORCE)
    set(PCRE2_SUPPORT_UNICODE ON CACHE BOOL "" FORCE)
    set(PCRE2_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(PCRE2_BUILD_PCRE2GREP OFF CACHE BOOL "" FORCE)
    if(MSVC AND BREGONIG_STATIC_CRT)
        set(PCRE2_STATIC_RUNTIME ON CACHE BOOL "" FORCE)
    else()
        set(PCRE2_STATIC_RUNTIME OFF CACHE BOOL "" FORCE)
    endif()

    FetchContent_Declare(
        pcre2
        GIT_REPOSITORY https://github.com/PCRE2Project/pcre2.git
        GIT_TAG        "${BREGONIG_PCRE2_TAG}"
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(pcre2)

    if(BREGONIG_STATIC_PCRE2)
        if(TARGET pcre2-16-static)
            set(BREGONIG_PCRE2_TARGET pcre2-16-static)
        elseif(TARGET pcre2-16)
            set(BREGONIG_PCRE2_TARGET pcre2-16)
        else()
            message(FATAL_ERROR "Could not locate pcre2-16 static target from FetchContent")
        endif()
        # Enable cross-module LTCG on PCRE2 static library itself in MSVC Release builds
        if(MSVC AND BREGONIG_ENABLE_LTCG AND TARGET ${BREGONIG_PCRE2_TARGET})
            target_compile_options(${BREGONIG_PCRE2_TARGET} PRIVATE $<$<CONFIG:Release>:/GL>)
        endif()
    else()
        if(TARGET pcre2-16-shared)
            set(BREGONIG_PCRE2_TARGET pcre2-16-shared)
        elseif(TARGET pcre2-16)
            set(BREGONIG_PCRE2_TARGET pcre2-16)
        else()
            message(FATAL_ERROR "Could not locate pcre2-16 shared target from FetchContent")
        endif()
    endif()
endif()

# ---------------------------------------------------------------------------
# bregonig.dll target
# ---------------------------------------------------------------------------
set(BREGONIG_SOURCES
    src/pattern_parser.cpp
    src/pcre2_wrapper.cpp
    src/dllmain.cpp
)

if(WIN32)
    if(BREGONIG_STATIC_PCRE2)
        set(BREGONIG_BUILD_FLAVOR "Standalone / Static PCRE2")
    else()
        set(BREGONIG_BUILD_FLAVOR "Dynamic PCRE2")
    endif()
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/src/bregonig.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/bregonig.rc"
        @ONLY
    )
    list(APPEND BREGONIG_SOURCES
        src/bregonig.def
        "${CMAKE_CURRENT_BINARY_DIR}/bregonig.rc"
    )
endif()

add_library(bregonig SHARED ${BREGONIG_SOURCES})

target_include_directories(bregonig
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(bregonig
    PRIVATE
        BREGONIG_EXPORTS
        UNICODE
        _UNICODE
)

if(BREGONIG_STATIC_PCRE2)
    target_compile_definitions(bregonig PRIVATE PCRE2_STATIC)
endif()

target_link_libraries(bregonig PRIVATE ${BREGONIG_PCRE2_TARGET})

set_target_properties(bregonig PROPERTIES
    OUTPUT_NAME "bregonig"
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

if(WIN32)
    set_target_properties(bregonig PROPERTIES PREFIX "")
endif()

if(MSVC)
    target_compile_options(bregonig PRIVATE /W4 /utf-8)
    if(BREGONIG_ENABLE_LTCG)
        target_compile_options(bregonig PRIVATE $<$<CONFIG:Release>:/GL>)
        target_link_options(bregonig PRIVATE $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>)
    endif()
else()
    target_compile_options(bregonig PRIVATE -Wall -Wextra -Wpedantic)
    if(BREGONIG_ENABLE_SANITIZERS)
        target_compile_options(bregonig PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(bregonig PRIVATE -fsanitize=address,undefined)
    endif()
endif()

# ---------------------------------------------------------------------------
# Unit tests
# ---------------------------------------------------------------------------
if(BREGONIG_BUILD_TESTS)
    enable_testing()
    find_package(Threads REQUIRED)

    add_executable(test_bregonig tests/test_bregonig.cpp)
    target_link_libraries(test_bregonig PRIVATE bregonig Threads::Threads)

    if(MSVC)
        target_compile_options(test_bregonig PRIVATE /W4 /utf-8)
    else()
        target_compile_options(test_bregonig PRIVATE -Wall -Wextra -Wpedantic)
        if(BREGONIG_ENABLE_SANITIZERS)
            target_compile_options(test_bregonig PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(test_bregonig PRIVATE -fsanitize=address,undefined)
        endif()
    endif()

    if(WIN32 AND NOT BREGONIG_STATIC_PCRE2 AND TARGET ${BREGONIG_PCRE2_TARGET})
        add_custom_command(TARGET test_bregonig POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:${BREGONIG_PCRE2_TARGET}>
                $<TARGET_FILE_DIR:test_bregonig>
            COMMENT "Copying pcre2-16.dll to output directory"
        )
    endif()

    add_test(NAME bregonig_unit_tests COMMAND test_bregonig)
endif()

# ---------------------------------------------------------------------------
# Micro-benchmark (loads any bregonig.dll dynamically on Windows for A/B comparison)
# ---------------------------------------------------------------------------
if(BREGONIG_BUILD_BENCHMARKS)
    add_executable(bench_bregonig tests/bench_bregonig.cpp)
    if(WIN32)
        target_include_directories(bench_bregonig PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
        add_dependencies(bench_bregonig bregonig)
    else()
        find_package(Threads REQUIRED)
        target_link_libraries(bench_bregonig PRIVATE bregonig Threads::Threads)
    endif()

    if(MSVC)
        target_compile_options(bench_bregonig PRIVATE /W4 /utf-8)
    else()
        target_compile_options(bench_bregonig PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()
