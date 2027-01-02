# GUI tests side by side (docs/lanes/guisplit1.md).
#
# Two GUI tests must not share a display (focus, pointer, clipboard), nor the settings and the temporary files. Each
# test labelled "gui" is given one of SBR_GUI_SLOTS slots, and a lock on it: with ctest -j, tests of different slots run
# side by side, tests of one slot one after another.
#   SBR_GUI_SLOTS=1 (default): one slot, the caller's display and folders: as before, -j is safe.
#   SBR_GUI_SLOTS=N: slot K has the display :(90+K) and the folder /tmp/sbr-gui/K; tools/ci/run_gui_tests.sh starts and
#   makes them, so run the tests with it (Linux only).
# Called at the end of the folder's CMakeLists.txt, whatever is added there: a new GUI test needs only its label.
set(SBR_GUI_SLOTS 1 CACHE STRING "Displays for the GUI tests (more than 1: run them with tools/ci/run_gui_tests.sh)")

function(sbr_give_gui_slots)
  if(NOT WIN32 AND SBR_GUI_SLOTS GREATER 1)
    set(slots ${SBR_GUI_SLOTS})
  else()
    set(slots 1)
  endif()
  get_property(tests DIRECTORY PROPERTY TESTS)
  set(next 0)
  foreach(test IN LISTS tests)
    get_test_property(${test} LABELS labels)
    if(NOT "gui" IN_LIST labels)
      continue()
    endif()
    math(EXPR slot "${next} % ${slots} + 1")
    math(EXPR next "${next} + 1")
    set_property(TEST ${test} APPEND PROPERTY RESOURCE_LOCK sbr_gui_slot_${slot})
    if(slots GREATER 1)
      math(EXPR display "90 + ${slot}")
      set(folder /tmp/sbr-gui/${slot})
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT
        DISPLAY=:${display} HOME=${folder}/home TMPDIR=${folder}/tmp
        XDG_CONFIG_HOME=${folder}/home/.config XDG_CACHE_HOME=${folder}/home/.cache
        XDG_DATA_HOME=${folder}/home/.local/share XDG_RUNTIME_DIR=${folder}/run)
    endif()
  endforeach()
endfunction()
cmake_language(DEFER CALL sbr_give_gui_slots)
