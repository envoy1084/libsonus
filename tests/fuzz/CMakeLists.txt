if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang"
   OR NOT SONUS_SANITIZE
   OR BUILD_TESTING
   OR SONUS_BUILD_CLI
   OR SONUS_INSTALL)
  message(FATAL_ERROR "Use the fuzz preset with Clang and libFuzzer")
endif()
target_compile_options(sonus PRIVATE -fsanitize=fuzzer-no-link)
add_executable(fuzz_patch patch.cpp)
target_link_libraries(fuzz_patch PRIVATE sonus::core)
sonus_development_options(fuzz_patch)
target_compile_options(fuzz_patch PRIVATE -fsanitize=fuzzer-no-link)
target_link_options(fuzz_patch PRIVATE -fsanitize=fuzzer)
