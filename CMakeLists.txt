cmake_minimum_required(VERSION 3.23)
project(
  sonus
  VERSION 0.0.1
  LANGUAGES CXX)

include(cmake/Development.cmake)

add_library(
  sonus STATIC
  src/version.cpp
  src/random/stream.cpp
  src/automation/evaluate.cpp
  src/automation/smoothing.cpp
  src/automation/compile.cpp
  src/modulation/routing.cpp
  src/modulation/render.cpp
  src/patch/modulation.cpp
  src/core/render_spec.cpp
  src/audio/audio_block.cpp
  src/audio/prepared_buffer.cpp
  src/dsp/oscillators/reference_tone.cpp
  src/io/pcm16_writer.cpp
  src/processing/processor.cpp
  src/processing/sine.cpp
  src/processing/gain.cpp
  src/catalog/builtins.cpp
  src/catalog/registry.cpp
  src/catalog/descriptor.cpp
  src/patch/parse.cpp
  src/patch/read.cpp
  src/patch/decode.cpp
  src/patch/write.cpp
  src/io/output_file.cpp
  src/graph/validate.cpp
  src/graph/resolve.cpp
  src/graph/schedule.cpp
  src/timeline/schedule.cpp
  src/timeline/transport.cpp
  src/graph/liveness.cpp
  src/graph/arena.cpp
  src/graph/execute.cpp)
add_library(sonus::core ALIAS sonus)
set_target_properties(
  sonus
  PROPERTIES CXX_EXTENSIONS OFF
             EXPORT_NAME core
             POSITION_INDEPENDENT_CODE ON)
target_compile_features(sonus PUBLIC cxx_std_23)
target_compile_definitions(sonus PRIVATE SONUS_VERSION="${PROJECT_VERSION}")
target_sources(
  sonus
  PUBLIC FILE_SET
         HEADERS
         BASE_DIRS
         include
         FILES
         include/sonus/version.hpp
         include/sonus/random/stream.hpp
         include/sonus/automation/lane.hpp
         include/sonus/modulation/routing.hpp
         include/sonus/automation/smoothing.hpp
         include/sonus/timeline/transport.hpp
         include/sonus/core/types.hpp
         include/sonus/core/status.hpp
         include/sonus/core/render_spec.hpp
         include/sonus/audio/audio_block.hpp
         include/sonus/audio/prepared_buffer.hpp
         include/sonus/processing/processor.hpp
         include/sonus/processing/builtins.hpp
         include/sonus/catalog/descriptor.hpp
         include/sonus/catalog/registry.hpp
         include/sonus/patch/patch.hpp
         include/sonus/patch/reader.hpp
         include/sonus/patch/writer.hpp
         include/sonus/graph/validation.hpp
         include/sonus/graph/compiler.hpp
         include/sonus/graph/render_instance.hpp)

sonus_development_options(sonus)
include(cmake/Install.cmake)

option(SONUS_BUILD_CLI "Build the offline sonus executable"
       ${PROJECT_IS_TOP_LEVEL})
if(SONUS_BUILD_CLI)
  add_subdirectory(apps/sonus)
endif()

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(BUILD_TESTING)
    add_subdirectory(tests)
  endif()
endif()
install(FILES schemas/patch.schema.json
        DESTINATION "${CMAKE_INSTALL_DATADIR}/sonus/schemas")
target_include_directories(sonus SYSTEM
                           PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
install(FILES third_party/nlohmann/LICENSE.MIT
        DESTINATION "${CMAKE_INSTALL_DATADIR}/sonus/licenses/nlohmann")

if(PROJECT_IS_TOP_LEVEL)
  include(cmake/Quality.cmake)
endif()
