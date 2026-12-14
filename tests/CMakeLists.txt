option(SONUS_REQUIRE_TESTS "Require every enabled feature's tests" OFF)
option(SONUS_LINK_ONLY
       "Only link target consumers without executing target programs"
       ${CMAKE_CROSSCOMPILING})
include(consumers.cmake)
if(SONUS_LINK_ONLY)
  if(SONUS_REQUIRE_TESTS)
    message(FATAL_ERROR "Full tests require a runnable target")
  endif()
  return()
endif()
# Keep contract checks active in optimized builds.
function(sonus_test name source)
  add_executable(${name} "${source}")
  target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(${name} PRIVATE sonus::core)
  sonus_development_options(${name})
  add_test(NAME ${name} COMMAND ${name})
endfunction()

sonus_test(render_spec core/render_spec.cpp)
sonus_test(audio_block audio/audio_block.cpp)
sonus_test(prepared_buffer audio/prepared_buffer.cpp)

sonus_test(reference_tone dsp/oscillators/reference_tone.cpp)
target_include_directories(reference_tone PRIVATE "${PROJECT_SOURCE_DIR}/src")

sonus_test(pcm16_writer io/pcm16_writer.cpp)
target_include_directories(pcm16_writer PRIVATE "${PROJECT_SOURCE_DIR}/src")

find_package(Python3 3.10 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME audio_report COMMAND "${Python3_EXECUTABLE}" -I
                                     "${CMAKE_CURRENT_SOURCE_DIR}/analysis.py")
  if(TARGET sonus_cli)
    add_test(
      NAME render_cli
      COMMAND
        "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/cli/render.py"
        "$<TARGET_FILE:sonus_cli>")
    add_test(
      NAME tone_cli
      COMMAND
        "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/cli/tone.py"
        "$<TARGET_FILE:sonus_cli>")
  endif()
endif()
sonus_test(processor processing/processor.cpp)
sonus_test(catalog_registry catalog/registry.cpp)
if(TARGET sonus_cli)
  target_include_directories(catalog_registry
                             PRIVATE "${PROJECT_SOURCE_DIR}/apps/sonus")
  target_sources(catalog_registry
                 PRIVATE "${PROJECT_SOURCE_DIR}/apps/sonus/catalog.cpp")
  target_compile_definitions(catalog_registry PRIVATE SONUS_TEST_CATALOG_EXPORT)
  if(Python3_Interpreter_FOUND)
    add_test(
      NAME catalog_cli
      COMMAND
        "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/cli/catalog.py"
        "$<TARGET_FILE:sonus_cli>")
  endif()
endif()

if(Python3_Interpreter_FOUND)
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" -I -c
            "from jsonschema import Draft202012Validator"
    RESULT_VARIABLE schema_import
    ERROR_QUIET)
  if(schema_import EQUAL 0)
    add_test(NAME patch_schema
             COMMAND "${Python3_EXECUTABLE}" -I
                     "${CMAKE_CURRENT_SOURCE_DIR}/patch/schema.py")
  endif()
endif()
find_program(SONUS_NODE_EXECUTABLE node)
if(SONUS_NODE_EXECUTABLE)
  add_test(NAME patch_seed COMMAND "${SONUS_NODE_EXECUTABLE}"
                                   "${CMAKE_CURRENT_SOURCE_DIR}/patch/seed.mjs")
endif()
sonus_test(patch_read patch/read.cpp)
sonus_test(patch_write patch/write.cpp)
set_tests_properties(patch_read patch_write PROPERTIES WORKING_DIRECTORY
                                                       "${PROJECT_SOURCE_DIR}")

sonus_test(graph_validation graph/validation.cpp)
if(TARGET sonus_cli AND Python3_Interpreter_FOUND)
  add_test(
    NAME graph_cli
    COMMAND
      "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/cli/graph.py"
      "$<TARGET_FILE:sonus_cli>")
endif()
sonus_test(graph_schedule graph/schedule.cpp)
target_include_directories(graph_schedule PRIVATE "${PROJECT_SOURCE_DIR}/src")
sonus_test(graph_memory graph/memory.cpp)
target_include_directories(graph_memory PRIVATE "${PROJECT_SOURCE_DIR}/src")
sonus_test(graph_render_instance graph/render_instance.cpp)

sonus_test(random_stream random/stream.cpp)
sonus_test(timeline_events timeline/events.cpp)
sonus_test(transport timeline/transport.cpp)
set_tests_properties(transport PROPERTIES WORKING_DIRECTORY
                                          "${PROJECT_SOURCE_DIR}")
find_package(Threads REQUIRED)
sonus_test(realtime_processing realtime/processing.cpp)
target_sources(realtime_processing PRIVATE realtime/heap.cpp)
target_link_libraries(realtime_processing PRIVATE Threads::Threads)
set_tests_properties(realtime_processing PROPERTIES WORKING_DIRECTORY
                                                    "${PROJECT_SOURCE_DIR}")
if(SONUS_RUNTIME_CHECK OR SONUS_SANITIZE)
  # Instrumented runtimes interpose the same allocation operators.
  target_compile_definitions(realtime_processing PRIVATE SONUS_INSTRUMENTED)
endif()
if(SONUS_RUNTIME_CHECK STREQUAL "realtime")
  target_compile_definitions(realtime_processing PRIVATE SONUS_RTSAN)
endif()
sonus_test(automation automation/lanes.cpp)
sonus_test(modulation modulation/routing.cpp)
set_tests_properties(modulation PROPERTIES WORKING_DIRECTORY
                                           "${PROJECT_SOURCE_DIR}")

get_property(
  _tests
  DIRECTORY
  PROPERTY TESTS)
foreach(name IN LISTS _tests)
  if(NOT name MATCHES "_consumer$")
    set_tests_properties(${name} PROPERTIES TIMEOUT 120)
    if(name MATCHES "_cli$|patch_seed|patch_schema|audio_report")
      set_tests_properties(${name} PROPERTIES LABELS integration)
    else()
      set_tests_properties(${name} PROPERTIES LABELS unit)
    endif()
  endif()
endforeach()
if(SONUS_REQUIRE_TESTS)
  set(_required audio_report patch_schema patch_seed embedded_consumer)
  if(SONUS_INSTALL)
    list(APPEND _required installed_consumer)
  endif()
  if(TARGET sonus_cli)
    list(APPEND _required tone_cli catalog_cli graph_cli render_cli)
  endif()
  foreach(name IN LISTS _required)
    if(NOT TEST ${name})
      message(
        FATAL_ERROR
          "Missing required test ${name}. Check Python, jsonschema and Node.")
    endif()
  endforeach()
endif()
