cmake_minimum_required (VERSION 3.25) # Debian Trixie 3.31

# Framework library — application shell lives in sibling Sample.
set(FOUNDATION_SRC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

set(_FOUNDATION_IS_ROOT FALSE)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(_FOUNDATION_IS_ROOT TRUE)
endif()

if(NOT _FOUNDATION_IS_ROOT)
    # Nested under Sample (or another consumer): skip utests here
    set(BUILD_TESTING OFF CACHE BOOL "Build unit tests" FORCE)
endif()

project(Foundation VERSION 0.3.1 LANGUAGES C CXX)

include(${FOUNDATION_SRC_ROOT}/tools/FoundationDist.cmake)

if(_FOUNDATION_IS_ROOT AND (
    CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT
    OR CMAKE_INSTALL_PREFIX STREQUAL "/usr/local"
    OR CMAKE_INSTALL_PREFIX MATCHES "^[A-Za-z]:/Program Files"
))
    set(CMAKE_INSTALL_PREFIX "${FOUNDATION_DIST_ROOT}" CACHE PATH "Install prefix" FORCE)
endif()

# Générateurs mono-config (Ninja, Make, MinGW Makefiles) : sans CMAKE_BUILD_TYPE, le cache peut rester en Release (-O3 -NDEBUG).
if(NOT CMAKE_CONFIGURATION_TYPES)
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Debug, Release, RelWithDebInfo, MinSizeRel" FORCE)
    endif()
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED True)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_VERBOSE_MAKEFILE OFF)
# clang-tidy / IDE : écrit build/compile_commands.json (Makefiles, Ninja, MinGW — no-op sous VS).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

################################################################################
# Packages
################################################################################
INCLUDE(tools/Packages.cmake)
INCLUDE(tools/FoundationPackages.cmake)

include(tools/Fetchjson.cmake)
add_subdirectory(src/tools/statemachine_gen)

add_foundation_packages()

################################################################################
# Third-party + libfoundation
################################################################################
include(tools/Fetchspdlog.cmake)
include(tools/Fetchboost.cmake)
include(tools/Fetchsqlite.cmake)
include(tools/Fetchpaho.cmake)

# mcp2221 required by driver/chip/_MCP2221 (always part of foundation)
if(NOT TARGET libmcp2221a_hid)
    if(NOT EXISTS "${FOUNDATION_SRC_ROOT}/lib/mcp2221a_hid/CMakeLists.txt")
        message(FATAL_ERROR "lib/mcp2221a_hid missing — run Build.sh / Build.ps1 fetch")
    endif()
    # Headers stay internal; Foundation dist publishes foundation API only.
    set(MCP2221A_HID_INSTALL_PUBLIC_HEADERS OFF CACHE INTERNAL "")
    add_subdirectory("${FOUNDATION_SRC_ROOT}/lib/mcp2221a_hid"
                     "${CMAKE_CURRENT_BINARY_DIR}/mcp2221a_hid")
endif()

# esplora_hid required by driver/board/_EsploraBoard HID pump
if(NOT TARGET libesplora_hid)
    if(NOT EXISTS "${FOUNDATION_SRC_ROOT}/lib/esplora_hid/CMakeLists.txt")
        message(FATAL_ERROR "lib/esplora_hid missing — run Build.sh / Build.ps1 fetch")
    endif()
    add_subdirectory("${FOUNDATION_SRC_ROOT}/lib/esplora_hid"
                     "${CMAKE_CURRENT_BINARY_DIR}/esplora_hid")
endif()

include(tools/FoundationLib.cmake)
foundation_add_static_library()

configure_file(
    "${FOUNDATION_SRC_ROOT}/src/FoundationVersion.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/include/FoundationVersion.h"
    @ONLY
)

################################################################################
# Compiler warnings & platform definitions
################################################################################
set(_FOUNDATION_COMMON_CLANG_GCC_WARNINGS
    -Wall
    -Wextra
    -Wnon-virtual-dtor
    -Wcast-align
    -Wunused
    -Wno-overloaded-virtual
    -Wdouble-promotion
    -Wshadow
    -Wpedantic
    -Wmisleading-indentation
    -Wnull-dereference
)

set(_FOUNDATION_GCC_EXTRA_WARNINGS
    -Wlogical-op
    -Wduplicated-cond
)

target_compile_options(foundation PRIVATE
    $<$<CXX_COMPILER_ID:Clang>:${_FOUNDATION_COMMON_CLANG_GCC_WARNINGS}>
    $<$<CXX_COMPILER_ID:GNU>:${_FOUNDATION_COMMON_CLANG_GCC_WARNINGS} ${_FOUNDATION_GCC_EXTRA_WARNINGS}>
    $<$<CXX_COMPILER_ID:MSVC>:/MP /permissive- /Zc:__cplusplus /EHsc /W4>
)

if(MSVC)
    target_compile_definitions(foundation PRIVATE _CRTDBG_MAP_ALLOC _BIND_TO_CURRENT_CRT_VERSION)
endif()

if(MINGW)
    set(SEARCH_DIRS "${TOOLCHAIN_BIN}")
    find_library(_LIBUSB_IMPLIB NAMES usb-1.0 libusb-1.0 NO_CMAKE_FIND_ROOT_PATH)
    if(_LIBUSB_IMPLIB)
        get_filename_component(_libusb_lib_dir "${_LIBUSB_IMPLIB}" DIRECTORY)
        list(APPEND SEARCH_DIRS "${_libusb_lib_dir}")
    endif()
endif()

################################################################################
# Dependencies & system libraries
################################################################################
target_compile_definitions(foundation PUBLIC BOOST_ALL_NO_LIB)

target_link_libraries(foundation PUBLIC
    $<BUILD_INTERFACE:spdlog::spdlog>
    $<BUILD_INTERFACE:nlohmann_json::nlohmann_json>
    $<BUILD_INTERFACE:Boost::signals2>
    $<BUILD_INTERFACE:FoundationBoostMsm>
    sqlite3
)

target_link_libraries(foundation PRIVATE
    $<BUILD_INTERFACE:libmcp2221a_hid>
    $<BUILD_INTERFACE:libesplora_hid>
    $<BUILD_INTERFACE:${_FOUNDATION_PAHO_TARGET}>
)

set(FOUNDATION_HAS_OPENSSL OFF)
if(ANDROID)
    target_link_libraries(foundation PUBLIC log)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(foundation PUBLIC c rt pthread)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBUSB QUIET IMPORTED_TARGET libusb-1.0)
        if(TARGET PkgConfig::LIBUSB)
            target_link_libraries(foundation PUBLIC PkgConfig::LIBUSB)
        endif()
    endif()
    find_package(OpenSSL QUIET)
    if(OpenSSL_FOUND)
        set(FOUNDATION_HAS_OPENSSL ON)
        target_compile_definitions(foundation PUBLIC FOUNDATION_HAS_SYSTEM_OPENSSL=1)
        target_link_libraries(foundation PUBLIC OpenSSL::SSL OpenSSL::Crypto)
    endif()
elseif(WIN32)
    target_link_libraries(foundation PUBLIC ws2_32 secur32 crypt32 bcrypt winscard)
endif()

if(_FOUNDATION_IS_ROOT)
    install(TARGETS foundation sqlite3
            EXPORT FoundationTargets
            ARCHIVE DESTINATION lib)

    # Install bundled third-party static libraries needed when linking foundation
    foreach(_bundled_target IN ITEMS
        libmcp2221a_hid
        libesplora_hid
        paho-mqttpp3-static
        paho-mqtt3as-static
        paho-mqtt3a-static
    )
        if(TARGET ${_bundled_target})
            install(FILES $<TARGET_FILE:${_bundled_target}> DESTINATION lib OPTIONAL)
        endif()
    endforeach()

    include(CMakePackageConfigHelpers)
    configure_package_config_file(
        "${FOUNDATION_SRC_ROOT}/tools/FoundationConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/FoundationConfig.cmake"
        INSTALL_DESTINATION lib/cmake/Foundation
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/FoundationConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )

    install(EXPORT FoundationTargets
            FILE FoundationTargets.cmake
            NAMESPACE Foundation::
            DESTINATION lib/cmake/Foundation)

    install(FILES
            "${CMAKE_CURRENT_BINARY_DIR}/FoundationConfig.cmake"
            "${CMAKE_CURRENT_BINARY_DIR}/FoundationConfigVersion.cmake"
            DESTINATION lib/cmake/Foundation)

    include(${FOUNDATION_SRC_ROOT}/tools/FoundationInstall.cmake)
    foundation_install_public_headers()

    # mcp2221 may still install headers when built from an older lib tag; drop them from Foundation dist.
    install(CODE "
    if(EXISTS \"\${CMAKE_INSTALL_PREFIX}/include/mcp2221a\")
      file(REMOVE_RECURSE \"\${CMAKE_INSTALL_PREFIX}/include/mcp2221a\")
    endif()
    ")
endif()

option(ENABLE_FUZZING "Build libFuzzer targets (Clang only)" OFF)
if(ENABLE_FUZZING)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        message(FATAL_ERROR "ENABLE_FUZZING requires Clang")
    endif()
    target_compile_options(foundation PRIVATE -fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer)
    target_link_options(foundation PRIVATE -fsanitize=fuzzer-no-link,address,undefined)
    add_subdirectory(tests/fuzz)
endif()

################################################################################
# Unit tests & coverage
################################################################################
option(BUILD_TESTING "Build unit tests" ON)
option(ENABLE_COVERAGE "Enable GCC/Clang code coverage instrumentation" OFF)

if(ENABLE_COVERAGE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(foundation PRIVATE --coverage -O0 -g)
    target_link_options(foundation PRIVATE --coverage)
endif()

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

################################################################################
# Release packaging (CPack)
################################################################################
if(_FOUNDATION_IS_ROOT)
    if(EXISTS "${FOUNDATION_SRC_ROOT}/LICENSE")
        install(FILES "${FOUNDATION_SRC_ROOT}/LICENSE"
            DESTINATION "."
            COMPONENT runtime
        )
    endif()

    file(GLOB _foundation_smd_schemas
        "${FOUNDATION_SRC_ROOT}/src/tools/design/statemachine/_schemas/foundation-smd-*.schema.json"
    )
    if(EXISTS "${FOUNDATION_SRC_ROOT}/src/tools/design/statemachine/_schemas/LICENSE-MIT")
        list(APPEND _foundation_smd_schemas
            "${FOUNDATION_SRC_ROOT}/src/tools/design/statemachine/_schemas/LICENSE-MIT"
        )
    endif()
    if(_foundation_smd_schemas)
        install(FILES ${_foundation_smd_schemas}
            DESTINATION share/Foundation/schemas
        )
    endif()

    set(_foundation_pkg_target "$ENV{BUILD_TARGET}")
    if(DEFINED FOUNDATION_DIST_TARGET AND NOT FOUNDATION_DIST_TARGET STREQUAL "")
        set(_foundation_pkg_target "${FOUNDATION_DIST_TARGET}")
    endif()
    if(_foundation_pkg_target STREQUAL "")
        string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}" _foundation_pkg_target)
    endif()

    set(CPACK_PACKAGE_NAME "${PROJECT_NAME}")
    set(CPACK_PACKAGE_VENDOR "pierre-quelin")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Foundation C++ framework")
    set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${_foundation_pkg_target}")
    set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)

    if(EXISTS "${FOUNDATION_SRC_ROOT}/LICENSE")
        set(CPACK_RESOURCE_FILE_LICENSE "${FOUNDATION_SRC_ROOT}/LICENSE")
    endif()

    if(WIN32)
        set(CPACK_GENERATOR "ZIP")
    elseif(ANDROID)
        set(CPACK_GENERATOR "TGZ")
    else()
        set(CPACK_GENERATOR "TGZ;DEB")
        set(CPACK_THREADS 0)
        set(CPACK_DEBIAN_PACKAGE_MAINTAINER "pierre-quelin")
        set(CPACK_DEBIAN_PACKAGE_SECTION "libdevel")
        if(ANDROID)
            set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
            set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "arm64")
        else()
            set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
        endif()
        set(CPACK_DEBIAN_COMPRESSION_TYPE "xz")
        set(CPACK_DEBIAN_COMPRESSION_LEVEL 9)
        set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
    endif()

    include(CPack)
endif()
