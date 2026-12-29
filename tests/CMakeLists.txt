# Unit tests — layout mirrors src/ (one *_test.cpp per package under test).

set(_FOUNDATION_ALL_SRCS_SAVED ${ALL_SRCS})
set(ALL_SRCS "")

include(${CMAKE_SOURCE_DIR}/tools/FoundationPackages.cmake)
# Core only: board packages need libmcp2221a_hid (linked by libfoundation, not utests).
# LoggerBoot.cpp needs logger controller + socket (same as the app).
add_package(util/logger)
add_package(util/logger/_Controller)
add_package(os/socket)
add_foundation_core_packages()
add_package(actsens/solenoid)
add_package(driver/chip/_PCA9539)
add_package(driver/chip/_PCA9633)
add_package(driver/chip/_PCA9635)
add_package(io/adc/_eventBus)
add_package(io/board/_eventBus)
add_package(io/in)
add_package(io/in/_eventBus)
add_package(io/in/_virtual)
add_package(io/led/_eventBus)
add_package(io/pwm/_eventBus)
# Out interfaces only — skip OutByMCP2221 (chip dep) in utests.
set(PKG_NAME io/out)
set(INC_FILE IOut.h)
configure_file(${CMAKE_BINARY_DIR}/trampoline.h ${CMAKE_BINARY_DIR}/include/io/out/IOut.h)
add_package(io/out/_eventBus)
add_package(io/out/_virtual)
add_package(io/pwm)
add_package(io/pwm/_virtual)
add_package(io/led)
add_package(io/led/_virtual)
# EsploraBoard stub (no chip deps) — interface headers only for board/adc
set(PKG_NAME io/board)
set(INC_FILE IBoard.h)
configure_file(${CMAKE_BINARY_DIR}/trampoline.h ${CMAKE_BINARY_DIR}/include/io/board/IBoard.h)
set(PKG_NAME io/adc)
set(INC_FILE IADC.h)
configure_file(${CMAKE_BINARY_DIR}/trampoline.h ${CMAKE_BINARY_DIR}/include/io/adc/IADC.h)
add_package(io/adc/_virtual)
add_package(io/board/_virtual)
add_package(driver/board/_EsploraBoard)

set(PKG_NAME tests/tools/design/statemachine)
set_inc_path(tests/statemachine)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/include/tests/statemachine")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/design/statemachine/GuardRuntime.h"
    "${CMAKE_BINARY_DIR}/include/tests/statemachine/GuardRuntime.h"
    COPYONLY
)
foundation_add_smd_statemachine(
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/design/statemachine/GuardRuntime.smd"
)

set(UTEST_PACKAGE_SRCS ${ALL_SRCS})
set(ALL_SRCS ${_FOUNDATION_ALL_SRCS_SAVED})

set(FOUNDATION_UTEST_SRCS
    actsens/solenoid/solenoid_test.cpp
    driver/board/esplora_board_test.cpp
    driver/chip/pca_i2c_test.cpp
    io/board/virtual_hardware_test.cpp
    io/in/in_eventbus_test.cpp
    io/io_eventbus_extra_test.cpp
    io/out/out_eventbus_test.cpp
    main.cpp
    tools/design/config/config_test.cpp
    tools/design/config/schema_validator_test.cpp
    tools/design/resilience/resilience_test.cpp
    tools/design/db/database_factory_test.cpp
    tools/design/db/db_api_test.cpp
    tools/design/db/schema_migrator_test.cpp
    tools/design/db/sqlite_database_test.cpp
    tools/design/factory/factory_test.cpp
    tools/design/ipc/event_bus_test.cpp
    tools/design/ipc/eventbus_factory_test.cpp
    tools/design/ipc/topic_scheme_test.cpp
    tools/design/ipc/bridge_protocol_test.cpp
    tools/design/ipc/transport_loopback_test.cpp
    protocol/serial/iso1745/iso1745_protocol_test.cpp
    protocol/usb/usb_aoa_transport_test.cpp
    tools/design/ipc/transport_mqtt_test.cpp
    tools/design/objkit/objkit_test.cpp
    tools/design/scheduler/scheduler_service_test.cpp
    tools/design/scheduler/scheduler_test.cpp
    tools/design/signal/signal_test.cpp
    tools/design/statemachine/GuardRuntime.cpp
    tools/design/statemachine/frontend_integration_test.cpp
    tools/design/statemachine/guard_runtime_test.cpp
    tools/design/statemachine/smd_generator_test.cpp
    tools/design/statemachine/smd_parser_test.cpp
    tools/design/statemachine/smd_plantuml_test.cpp
    tools/design/time/time_test.cpp
    os/env/env_test.cpp
    os/serport/serport_eventbus_test.cpp
    os/serport/serport_pty_test.cpp
    os/smartcard/ccid_protocol_test.cpp
    os/socket/socket_test.cpp
    os/startup/logger_boot_test.cpp
    os/startup/main_ini_test.cpp
    os/sync/sync_test.cpp
    os/thread/thread_test.cpp
    os/timer/timer_test.cpp
    util/chrono/chrono_test.cpp
    util/chrono/local_test.cpp
    util/error/result_test.cpp
    util/logger/logger_commands_test.cpp
    util/logger/wire_trace_test.cpp
    util/logger/tcp_logger_hub_test.cpp
)

add_executable(foundation_utests
    ${FOUNDATION_UTEST_SRCS}
    ${UTEST_PACKAGE_SRCS}
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "" FILES ${FOUNDATION_UTEST_SRCS})

if(WIN32)
    add_custom_command(TARGET foundation_utests POST_BUILD
        COMMAND "$<$<BOOL:$<TARGET_RUNTIME_DLLS:foundation_utests>>:${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:foundation_utests>;$<TARGET_FILE_DIR:foundation_utests>>"
        COMMAND_EXPAND_LISTS
        VERBATIM
    )
endif()

if(MSVC AND (CMAKE_CXX_FLAGS MATCHES "/fsanitize=address" OR CMAKE_C_FLAGS MATCHES "/fsanitize=address"))
    get_filename_component(_msvc_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(_asan_dll "${_msvc_bin_dir}/clang_rt.asan_dynamic-x86_64.dll")
    if(EXISTS "${_asan_dll}")
        add_custom_command(TARGET foundation_utests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${_asan_dll}"
                $<TARGET_FILE_DIR:foundation_utests>
            VERBATIM
        )
    endif()
endif()

if(WIN32 AND DEFINED OPENSSL_INCLUDE_DIR)
    get_filename_component(_openssl_root "${OPENSSL_INCLUDE_DIR}" DIRECTORY)
    file(GLOB _openssl_dlls "${_openssl_root}/bin/libssl-*.dll" "${_openssl_root}/bin/libcrypto-*.dll")
    if(_openssl_dlls)
        add_custom_command(TARGET foundation_utests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${_openssl_dlls}
                $<TARGET_FILE_DIR:foundation_utests>
            VERBATIM
        )
    endif()
endif()

target_link_libraries(foundation_utests PRIVATE
    Boost::included_unit_test_framework
    Boost::signals2
    FoundationBoostMsm
    nlohmann_json::nlohmann_json
    spdlog::spdlog
    sqlite3
    libesplora_hid
    ${_FOUNDATION_PAHO_TARGET}
)

target_compile_definitions(foundation_utests PRIVATE
    "FOUNDATION_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\""
)

target_include_directories(foundation_utests PRIVATE
    ${CMAKE_BINARY_DIR}/include
)

if(WIN32)
    target_compile_definitions(foundation_utests PRIVATE NOMINMAX NOGDI)
endif()

# main.cpp pulls in Boost.Test's amalgamated debug.ipp (GetProcAddress casts).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set_source_files_properties(main.cpp PROPERTIES COMPILE_OPTIONS "-Wno-cast-function-type")
endif()

if(ANDROID)
    target_link_libraries(foundation_utests PRIVATE log)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(foundation_utests PRIVATE pthread)
    if(TARGET PkgConfig::LIBUSB)
        target_link_libraries(foundation_utests PRIVATE PkgConfig::LIBUSB)
    endif()
    if(OpenSSL_FOUND)
        target_compile_definitions(foundation_utests PRIVATE FOUNDATION_HAS_SYSTEM_OPENSSL=1)
        target_link_libraries(foundation_utests PRIVATE OpenSSL::SSL OpenSSL::Crypto)
    endif()
elseif(WIN32)
    target_link_libraries(foundation_utests PRIVATE ws2_32 secur32 crypt32 bcrypt winscard)
endif()

target_compile_options(foundation_utests PRIVATE
    $<$<CXX_COMPILER_ID:Clang>:${_FOUNDATION_COMMON_CLANG_GCC_WARNINGS}>
    $<$<CXX_COMPILER_ID:GNU>:${_FOUNDATION_COMMON_CLANG_GCC_WARNINGS} ${_FOUNDATION_GCC_EXTRA_WARNINGS}>
    $<$<CXX_COMPILER_ID:MSVC>:/permissive- /Zc:__cplusplus /EHsc /W4 /Z7>
)

if(ENABLE_COVERAGE)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        target_compile_options(foundation_utests PRIVATE -fprofile-instr-generate -fcoverage-mapping -O0 -g)
        target_link_options(foundation_utests PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(foundation_utests PRIVATE --coverage -O0 -g)
        target_link_options(foundation_utests PRIVATE --coverage)
    endif()
endif()

option(ENABLE_BENCHMARK "Build Callgrind performance benchmark target" OFF)
if(ENABLE_BENCHMARK)
    add_executable(foundation_bench
        bench/foundation_bench.cpp
    )
    target_link_libraries(foundation_bench PRIVATE foundation)
    target_compile_definitions(foundation_bench PRIVATE
        "FOUNDATION_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\""
    )
endif()

add_test(NAME foundation_utests COMMAND foundation_utests)

# Common test sources for the Android JNI bridge seam
set(FOUNDATION_ANDROID_BRIDGE_UTEST_SRCS
    main.cpp
    tools/design/ipc/android_jni_bridge_test.cpp
    ${CMAKE_SOURCE_DIR}/src/tools/design/ipc/_android/JniBridgeTransport.cpp
    ${CMAKE_SOURCE_DIR}/src/tools/design/ipc/BridgeProtocol.cpp
    ${CMAKE_SOURCE_DIR}/src/tools/design/ipc/TlsPairing.cpp
    ${CMAKE_SOURCE_DIR}/src/os/thread/CpuAffinity.cpp
)
set(FOUNDATION_ANDROID_BRIDGE_UTEST_LIBS
    Boost::included_unit_test_framework
    nlohmann_json::nlohmann_json
)

# Platform-specific sources and system libraries
if(WIN32)
    list(APPEND FOUNDATION_ANDROID_BRIDGE_UTEST_SRCS
        ${CMAKE_SOURCE_DIR}/src/os/thread/_windows/Thread.cpp
    )
elseif(ANDROID)
    list(APPEND FOUNDATION_ANDROID_BRIDGE_UTEST_SRCS
        ${CMAKE_SOURCE_DIR}/src/os/thread/_linux/Thread.cpp
    )
    list(APPEND FOUNDATION_ANDROID_BRIDGE_UTEST_LIBS log)
elseif(UNIX)
    list(APPEND FOUNDATION_ANDROID_BRIDGE_UTEST_SRCS
        ${CMAKE_SOURCE_DIR}/src/os/thread/_linux/Thread.cpp
    )
    list(APPEND FOUNDATION_ANDROID_BRIDGE_UTEST_LIBS pthread)
endif()

add_executable(foundation_android_bridge_utests
    ${FOUNDATION_ANDROID_BRIDGE_UTEST_SRCS}
)
target_include_directories(foundation_android_bridge_utests PRIVATE
    ${CMAKE_BINARY_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(foundation_android_bridge_utests PRIVATE
    ${FOUNDATION_ANDROID_BRIDGE_UTEST_LIBS}
)
add_test(NAME foundation_android_bridge_utests COMMAND foundation_android_bridge_utests)
add_dependencies(foundation_utests foundation_android_bridge_utests)

# Runtime libusb: MSVC → DLL installée dans dist/ via Fetchlibusb (pas de copie locale).
# Linux / mingw : lib système (pkg-config / toolchain PATH), rien à préfixer ici.
if(MSVC AND DEFINED FOUNDATION_DIST_ROOT)
    set_tests_properties(foundation_utests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${FOUNDATION_DIST_ROOT}")
endif()
