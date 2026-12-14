option(SONUS_SANITIZE "Check memory access and undefined behavior" OFF)

if(SONUS_SANITIZE AND (MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES
                               "^(AppleClang|Clang|GNU)$"))
  message(
    FATAL_ERROR "SONUS_SANITIZE requires GCC or Clang with Unix-style flags")
endif()

# Apply diagnostics privately so consumers choose their own warning policy.
function(sonus_development_options target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic
                                             -Wconversion -Wshadow)
  endif()
  if(SONUS_SANITIZE)
    target_compile_options(
      ${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
                        -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  endif()
endfunction()
