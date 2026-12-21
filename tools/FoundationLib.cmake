option(FOUNDATION_WHOLE_ARCHIVE
       "Link the entire libfoundation archive (all factory registrars)"
       OFF)

function(foundation_add_static_library)
    if(NOT ALL_SRCS)
        message(FATAL_ERROR "foundation_add_static_library: ALL_SRCS is empty — add packages first")
    endif()

    add_library(foundation STATIC ${ALL_SRCS})
    add_library(Foundation::foundation ALIAS foundation)

    target_include_directories(foundation PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR};${CMAKE_CURRENT_BINARY_DIR}/include>
        $<INSTALL_INTERFACE:include>
        $<INSTALL_INTERFACE:include/third_party>
    )

    if(WIN32)
        target_compile_definitions(foundation PUBLIC NOMINMAX NOGDI)
    endif()
endfunction()

function(foundation_link_application app_target)
    set(_target foundation)
    if(TARGET Foundation::foundation AND NOT TARGET foundation)
        set(_target Foundation::foundation)
    endif()
    if(FOUNDATION_WHOLE_ARCHIVE)
        if(MSVC)
            target_link_libraries(${app_target} PRIVATE
                "$<LINK_LIBRARY:WHOLE_ARCHIVE,${_target}>")
        else()
            target_link_libraries(${app_target} PRIVATE
                -Wl,--whole-archive ${_target} -Wl,--no-whole-archive)
        endif()
    else()
        target_link_libraries(${app_target} PRIVATE ${_target})
    endif()
endfunction()
