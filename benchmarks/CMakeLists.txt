find_package(benchmark CONFIG REQUIRED)
add_executable(render_benchmark render.cpp)
target_link_libraries(render_benchmark PRIVATE sonus::core benchmark::benchmark)
sonus_development_options(render_benchmark)
