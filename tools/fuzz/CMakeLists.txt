# docs/lanes/robust1.md: broken files and command arguments made by machine (off by default: -DSBR_BUILD_FUZZ=ON,
# best with -fsanitize=address,undefined). tools/fuzz/run.py runs it in parts and gathers what it finds.
add_executable(sbr_fuzz main.cpp)
target_link_libraries(sbr_fuzz PRIVATE sbr::core nlohmann_json::nlohmann_json)
