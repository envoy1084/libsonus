add_executable(
  sonus_cli
  main.cpp
  catalog.cpp
  arguments.cpp
  tone.cpp
  graph.cpp
  inspect.cpp
  offline.cpp
  render.cpp)
set_target_properties(
  sonus_cli
  PROPERTIES OUTPUT_NAME sonus
             CXX_EXTENSIONS OFF
             RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
target_link_libraries(sonus_cli PRIVATE sonus::core)
target_include_directories(sonus_cli PRIVATE "${PROJECT_SOURCE_DIR}/src")
sonus_development_options(sonus_cli)
if(SONUS_INSTALL)
  install(TARGETS sonus_cli RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
target_include_directories(sonus_cli SYSTEM
                           PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
