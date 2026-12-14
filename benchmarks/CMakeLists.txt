find_package(benchmark CONFIG REQUIRED)
add_executable(render_benchmark render.cpp primitives.cpp
                                ../tests/realtime/heap.cpp)
target_include_directories(render_benchmark PRIVATE ../tests/realtime)
target_link_libraries(render_benchmark PRIVATE sonus::core benchmark::benchmark)
sonus_development_options(render_benchmark)
target_compile_definitions(
  render_benchmark
  PRIVATE
    SONUS_BENCH_CXX="${CMAKE_CXX_COMPILER_ID}-${CMAKE_CXX_COMPILER_VERSION}"
    SONUS_BENCH_BUILD="$<CONFIG>"
    SONUS_BENCH_SYSTEM="${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
