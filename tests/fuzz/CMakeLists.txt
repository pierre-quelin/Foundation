set(_FUZZ_FLAGS -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer -O1 -g)

foreach(_fuzz_name IN ITEMS fuzz_json fuzz_config fuzz_smd_parser)
    add_executable(${_fuzz_name} ${_fuzz_name}.cpp)
    target_link_libraries(${_fuzz_name} PRIVATE foundation)
    target_compile_options(${_fuzz_name} PRIVATE ${_FUZZ_FLAGS})
    target_link_options(${_fuzz_name} PRIVATE ${_FUZZ_FLAGS})
endforeach()
