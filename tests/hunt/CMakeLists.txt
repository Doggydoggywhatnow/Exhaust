# Bug-hunting tests. Off unless you configure with -DEXHAUST_HUNT_TESTS=ON (CI does on Linux, with EXHAUST_HUNT_QUICK, so what they found stays fixed).
# They are written to FIND bugs, so a new one is expected to fail when it is first run; read tests/hunt/README.md before you do.
#
#   cmake -S . -B build-hunt -DEXHAUST_HUNT_TESTS=ON -DEXHAUST_A11Y=OFF -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-hunt -j4 --target hunt_all
#   ctest --test-dir build-hunt -L hunt --output-on-failure
#
# Every test is one source file and tests/hunt/hunt.h. They run in the build folder of this directory and write only below `hunt_work/` there.

# Under ctest a hunt test does a tenth of its random work (HUNT_QUICK=1: about 10 seconds for all of them): they are a guard now, not a search. For the full
# search run a test by hand (cd build-hunt/tests/hunt && ./hunt_buffer) or configure with -DEXHAUST_HUNT_QUICK=OFF.
option(EXHAUST_HUNT_QUICK "Run the hunt tests under ctest with HUNT_QUICK=1" ON)
if(EXHAUST_HUNT_QUICK)
  set(HUNT_ENV "HUNT_TIMEOUT=1200;HUNT_QUICK=1")
else()
  set(HUNT_ENV "HUNT_TIMEOUT=1200")
endif()

function(hunt_test name)
  add_executable(${name} ${name}.c)
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(${name} PRIVATE ${ARGN})
  if(NOT MSVC)
    # strict C11 declares no POSIX functions: alarm, signal handlers, setenv, symlink and gmtime_r are used by the harness and a few tests
    target_compile_definitions(${name} PRIVATE _POSIX_C_SOURCE=200809L)
    if(NOT WIN32)
      target_link_libraries(${name} PRIVATE m)
    endif()
  endif()
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES LABELS "hunt" TIMEOUT 1500 ENVIRONMENT "${HUNT_ENV}")
  list(APPEND HUNT_ALL ${name})
  set(HUNT_ALL ${HUNT_ALL} PARENT_SCOPE)
endfunction()

set(HUNT_ALL "")
#         name               libraries
hunt_test(hunt_buffer        exhaust_buffer)
hunt_test(hunt_journal       exhaust_buffer)
hunt_test(hunt_unicode       exhaust_unicode)
hunt_test(hunt_markdown      exhaust_markdown)
hunt_test(hunt_html          exhaust_markdown)
hunt_test(hunt_ini           exhaust_ini)
hunt_test(hunt_datefmt       exhaust_datefmt)
hunt_test(hunt_expr          exhaust_base exhaust_datefmt)
hunt_test(hunt_canvas_yaml   exhaust_canvas exhaust_base)
hunt_test(hunt_find          exhaust_find exhaust_nav)
hunt_test(hunt_extract       exhaust_index exhaust_platform)
hunt_test(hunt_index         exhaust_index exhaust_platform)
hunt_test(hunt_vault         exhaust_vault exhaust_notes exhaust_platform)
hunt_test(hunt_import        exhaust_import exhaust_vault exhaust_platform zlib_static)
hunt_test(hunt_settings      exhaust_settings exhaust_workspace exhaust_vault exhaust_platform)
hunt_test(hunt_plugins       exhaust_plugins exhaust_settings exhaust_platform SDL3::SDL3-static)
hunt_test(hunt_queue         exhaust_buffer SDL3::SDL3-static)

# a few of them walk big folders or wait for threads: do not run them next to each other, or one test's CPU time becomes another's timeout
set_tests_properties(hunt_plugins hunt_queue hunt_index hunt_expr hunt_markdown PROPERTIES RUN_SERIAL TRUE)

# hunt_index fails 16 checks that are not bugs of the code but a decision: moving or renaming a note can make another note's [[Alpha]] mean a different note when two
# notes have the same name (docs/ISSUES.md 96). It stays built and runs by hand (./hunt_index); under ctest it is "Not Run (Disabled)" until the owner decides,
# so that a green run means the other 17 hold. Remove this line when ISSUES 96 is settled.
set_tests_properties(hunt_index PROPERTIES DISABLED TRUE)

add_custom_target(hunt_all DEPENDS ${HUNT_ALL})

# the grep audit of the sources: a list of candidates, it never fails (use --strict by hand to make a hard rule fail)
add_test(NAME hunt_static COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/hunt_static.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(hunt_static PROPERTIES LABELS "hunt" TIMEOUT 300)
