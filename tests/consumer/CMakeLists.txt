cmake_minimum_required(VERSION 3.23)
project(sonus_consumer LANGUAGES CXX)

find_package(sonus CONFIG REQUIRED PATHS "${CMAKE_PREFIX_PATH}" NO_DEFAULT_PATH)
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE sonus::core)

enable_testing()
add_test(NAME version COMMAND consumer "${EXPECTED_VERSION}")
