set(SONUS_RUNTIME_CHECK
    ""
    CACHE STRING "Extra runtime check: thread or realtime")
if(SONUS_RUNTIME_CHECK)
  if(SONUS_SANITIZE
     OR SONUS_COVERAGE
     OR MSVC
     OR NOT SONUS_RUNTIME_CHECK MATCHES "^(thread|realtime)$")
    message(
      FATAL_ERROR "Use thread or realtime alone with a Unix-style compiler")
  endif()
  include(CheckCXXCompilerFlag)
  set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=${SONUS_RUNTIME_CHECK}")
  check_cxx_compiler_flag("-fsanitize=${SONUS_RUNTIME_CHECK}"
                          SONUS_HAS_${SONUS_RUNTIME_CHECK})
  unset(CMAKE_REQUIRED_LINK_OPTIONS)
  if(NOT SONUS_HAS_${SONUS_RUNTIME_CHECK})
    message(FATAL_ERROR "Compiler lacks the selected sanitizer runtime")
  endif()
endif()
option(SONUS_COVERAGE "Instrument targets for LLVM source coverage" OFF)
if(SONUS_COVERAGE AND (MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang"))
  message(FATAL_ERROR "SONUS_COVERAGE needs Clang with LLVM profile tools")
endif()
option(SONUS_SANITIZE "Check memory access and undefined behavior" OFF)

if(SONUS_SANITIZE AND (MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES
                               "^(AppleClang|Clang|GNU)$"))
  message(
    FATAL_ERROR "SONUS_SANITIZE requires GCC or Clang with Unix-style flags")
endif()

# Apply diagnostics privately so consumers choose their own warning policy.
function(sonus_development_options target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic
                                             -Wconversion -Wshadow)
  endif()
  if(SONUS_RUNTIME_CHECK)
    target_compile_options(${target} PRIVATE "-fsanitize=${SONUS_RUNTIME_CHECK}"
                                             -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE "-fsanitize=${SONUS_RUNTIME_CHECK}")
  endif()
  if(SONUS_COVERAGE)
    # Give inline functions a real profile in every instrumented executable.
    target_compile_options(
      ${target} PRIVATE -femit-all-decls -fprofile-instr-generate
                        -fcoverage-mapping)
    target_link_options(${target} PRIVATE -fprofile-instr-generate)
  endif()
  if(SONUS_SANITIZE)
    target_compile_options(
      ${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
                        -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  endif()
endfunction()
