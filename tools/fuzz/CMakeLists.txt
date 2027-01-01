# docs/lanes/robust1.md: broken files and command arguments made by machine (off by default: -DSBR_BUILD_FUZZ=ON,
# best with -fsanitize=address,undefined). tools/fuzz/run.py runs it in parts and gathers what it finds.
# docs/lanes/fuzz1.md: commands one after another (Sequence.cpp); run_seq.py runs them, shrink.py makes a find short.
add_executable(sbr_fuzz main.cpp Sequence.cpp Watch.cpp Each.cpp)
target_link_libraries(sbr_fuzz PRIVATE sbr::core nlohmann_json::nlohmann_json)
# docs/lanes/importfuzz1.md: each broken file in a process of its own (Each.cpp, run_each.py); the pictures as the screen reads them.
find_package(Qt6 QUIET COMPONENTS Gui)
if(Qt6Gui_FOUND)
  target_link_libraries(sbr_fuzz PRIVATE Qt6::Gui)
  target_compile_definitions(sbr_fuzz PRIVATE SBR_FUZZ_QT)
endif()
# docs/lanes/uifuzz1.md: the screen used at random (run_ui.py runs it in parts, on displays of its own, and shrinks a find).
if(SBR_BUILD_APP)
  find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
  find_package(Qt6 QUIET COMPONENTS GuiPrivate)
  add_executable(sbr_ui_fuzz UiFuzz.cpp ${PROJECT_SOURCE_DIR}/assets/materials/builtin/integration/materials.qrc)
  set_target_properties(sbr_ui_fuzz PROPERTIES AUTORCC ON ENABLE_EXPORTS ON)
  target_link_libraries(sbr_ui_fuzz PRIVATE sbr_ui Qt6::GuiPrivate nlohmann_json::nlohmann_json ${CMAKE_DL_LIBS})
endif()
