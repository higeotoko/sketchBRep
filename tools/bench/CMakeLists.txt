add_executable(sbr_bench main.cpp)
target_link_libraries(sbr_bench PRIVATE sbr::core nlohmann_json::nlohmann_json)

# Lane perf6: the window's own waits (moving a wall, drawing the screen again). Built by name: ninja sbr_window_bench.
if(SBR_BUILD_APP)
  find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Network PrintSupport)
  add_executable(sbr_window_bench EXCLUDE_FROM_ALL window.cpp)
  target_include_directories(sbr_window_bench PRIVATE ${PROJECT_SOURCE_DIR}/src/app)
  target_link_libraries(sbr_window_bench PRIVATE sbr_ui)
  # Lane guispeed1: every thing a person does in the window, one at a time. Built by name: ninja sbr_gui_speed.
  add_executable(sbr_gui_speed EXCLUDE_FROM_ALL gui_speed.cpp)
  target_include_directories(sbr_gui_speed PRIVATE ${PROJECT_SOURCE_DIR}/src/app)
  target_link_libraries(sbr_gui_speed PRIVATE sbr_ui nlohmann_json::nlohmann_json)
endif()
# Lane perf6: a wall moved after its shadow against one moved without. Built by name: ninja sbr_shadow_moves.
add_executable(sbr_shadow_moves EXCLUDE_FROM_ALL shadow_moves.cpp)
target_link_libraries(sbr_shadow_moves PRIVATE sbr::core)
