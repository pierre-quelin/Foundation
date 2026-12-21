function(foundation_install_public_headers)
    get_property(_rels GLOBAL PROPERTY FOUNDATION_PUBLIC_HEADER_RELPATHS)
    get_property(_srcs GLOBAL PROPERTY FOUNDATION_PUBLIC_HEADER_SOURCES)
    if(NOT _rels)
        message(WARNING "foundation_install_public_headers: no public headers registered (add_inc)")
        return()
    endif()

    list(LENGTH _rels _count)
    math(EXPR _last "${_count} - 1")
    foreach(i RANGE 0 ${_last})
        list(GET _rels ${i} _rel)
        list(GET _srcs ${i} _src)
        get_filename_component(_dir "${_rel}" DIRECTORY)
        if(_dir)
            set(_dest "include/${_dir}")
        else()
            set(_dest "include")
        endif()
        install(FILES "${_src}" DESTINATION "${_dest}")
    endforeach()

    # Generated FoundationVersion.h
    if(EXISTS "${CMAKE_CURRENT_BINARY_DIR}/include/FoundationVersion.h")
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/include/FoundationVersion.h"
                DESTINATION "include")
    endif()

    # Self-contained header-only third-party headers needed by Foundation public API
    if(EXISTS "${_JSON_ROOT}/include/nlohmann")
        install(DIRECTORY "${_JSON_ROOT}/include/nlohmann"
                DESTINATION "include/third_party")
    endif()
    if(EXISTS "${_SPDLOG_ROOT}/include/spdlog")
        install(DIRECTORY "${_SPDLOG_ROOT}/include/spdlog"
                DESTINATION "include/third_party")
    endif()
    if(EXISTS "${BOOST_ROOT}/boost")
        install(DIRECTORY "${BOOST_ROOT}/boost"
                DESTINATION "include/third_party")
    endif()

    # Bundle LGPL-3.0 / GPL-3.0, MIT schema license, and third-party notices
    set(_legal_files
        "${FOUNDATION_SRC_ROOT}/LICENSE"
        "${FOUNDATION_SRC_ROOT}/COPYING.GPL3"
        "${FOUNDATION_SRC_ROOT}/THIRD_PARTY_NOTICES.md"
        "${FOUNDATION_SRC_ROOT}/src/tools/design/statemachine/_schemas/LICENSE-MIT"
    )
    foreach(_legal IN LISTS _legal_files)
        if(EXISTS "${_legal}")
            install(FILES "${_legal}" DESTINATION ".")
        endif()
    endforeach()
endfunction()
