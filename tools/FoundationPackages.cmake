#
# Foundation framework packages (util, tools/design, os, drivers, io, actsens).
# Shared by the main target and foundation_utests — not split by porting phase.
#

macro(add_foundation_core_packages)
    add_package(util/chrono)

    add_package(tools/design/config)
    add_package(tools/design/factory)
    add_package(tools/design/db)
    add_package(tools/design/ipc)
    add_package(protocol/serial/iso1745)
    add_package(protocol/usb)
    add_package(tools/design/scheduler)
    add_package(tools/design/time)
    add_package(tools/design/statemachine)
    add_package(tools/design/objkit)

    # Demo + foundation_utests (frontend_integration_test)
    add_package(sample/statemachine)

    add_package(os/env)
    add_package(os/sync)
    add_package(os/thread)
    add_package(os/timer)
    add_package(os/serport)
    add_package(os/serport/_eventBus)
    add_package(os/smartcard)
    add_package(os/startup)

    if ("$ENV{BUILD_TARGET}" STREQUAL "")
        message(FATAL_ERROR
            "BUILD_TARGET is not set. Inspect <build_target> entries in Description.xml "
            "or run: python3 tools/Dependencies.py -d Description.xml resolve --build-target <target>")
    elseif ("$ENV{BUILD_TARGET}" MATCHES "linux-(x86|aarch64).*" OR (UNIX AND NOT APPLE AND "$ENV{BUILD_TARGET}" STREQUAL ""))
        add_package(util/chrono/_linux)
        add_package(os/sync/_linux)
        add_package(os/thread/_linux)
        add_package(os/timer/_linux)
        add_package(os/serport/_linux)
        add_package(os/smartcard/_linux)
    elseif ("$ENV{BUILD_TARGET}" MATCHES "msvc([0-9]+|-latest)" OR
            "$ENV{BUILD_TARGET}" STREQUAL "mingw64")
        add_package(util/chrono/_windows)
        add_package(os/sync/_windows)
        add_package(os/thread/_windows)
        add_package(os/timer/_windows)
        add_package(os/serport/_windows)
        add_package(os/smartcard/_windows)
    else()
        message(FATAL_ERROR
            "Unsupported BUILD_TARGET='$ENV{BUILD_TARGET}'. "
            "Check <build_target> entries in Description.xml.")
    endif()
endmacro()

macro(add_foundation_board_packages)
    # Board / chip drivers, IO adapters, actuators-sensors (framework surface)
    add_package(actsens/solenoid)
    add_package(driver/board/_EsploraBoard)
    add_package(driver/chip/_MCP2221)
    add_package(driver/chip/_PCA9539)
    add_package(driver/chip/_PCA9633)
    add_package(driver/chip/_PCA9635)
    add_package(io/adc)
    add_package(io/board)
    add_package(io/in)
    add_package(io/in/_eventBus)
    add_package(io/led)
    add_package(io/out)
    add_package(io/out/_eventBus)
    add_package(io/pwm)
endmacro()

macro(add_foundation_packages)
    add_foundation_core_packages()
    add_foundation_board_packages()
endmacro()
