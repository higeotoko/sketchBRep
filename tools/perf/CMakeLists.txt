# Lane guispeed2 (docs/lanes/guispeed2.md): how long the windows take nothing in. Built by name: ninja sbr_gui_waits.
if(SBR_BUILD_APP)
  find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Network PrintSupport)
  add_executable(sbr_gui_waits EXCLUDE_FROM_ALL gui_waits.cpp)
  target_include_directories(sbr_gui_waits PRIVATE ${PROJECT_SOURCE_DIR}/src/app)
  target_link_libraries(sbr_gui_waits PRIVATE sbr_ui nlohmann_json::nlohmann_json)
endif()
