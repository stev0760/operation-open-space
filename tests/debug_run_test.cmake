# The determinism test of the debug mode (ADR 0018 decision 5), run by CTest in every Windows build:
#
#   cmake -DIS_PROGRAM=<inspace.exe> -DIS_ORIGINAL_DIR=<the game's files> -DIS_INPUTS=<tests/debug>
#         -DIS_WORK=<a directory of the test's own> [-DIS_WINE=<wine> -DIS_PREFIX=<Wine prefix>]
#         [-DIS_PYTHON=<python3> -DIS_COMPARE=<compare_state_logs.py>] -P tests/debug_run_test.cmake
#
# The program plays tests/debug/session.txt twice, each time in a directory of its own with fresh copies
# of the inputs (a run changes its INI and leaves saves), and then the record of the first run. The three
# state logs must be the same: the World's digest at every frame and at every wave's end. After them come
# short runs that must not end well, each with its exit code and a piece of its last line. A pass deletes
# what the runs wrote; after a failure it stays in IS_WORK. Without the game's files the test is skipped.
cmake_minimum_required(VERSION 3.20)

if(NOT EXISTS "${IS_ORIGINAL_DIR}/INSPACE.EXE")
  message(STATUS "SKIPPED: the game's files are not here")  # tests/CMakeLists.txt looks for this line
  return()
endif()

if(IS_WINE)
  include("${CMAKE_CURRENT_LIST_DIR}/../cmake/debug-prefix.cmake")
  is_enter_debug_prefix("${IS_WINE}" "${IS_PREFIX}")
endif()
unset(ENV{IS_TEST_BRIEFING})
unset(ENV{IS_AUDIO_DUMP})

# Runs the program in the new directory IS_WORK/`run` with copies of the inputs, of INSPACE.INI only where
# there is none yet, and with `script`. ARGN: more of the command line. The exit code goes into _code and
# the last line of the debug run into _result.
macro(start run script game)
  set(_dir "${IS_WORK}/${run}")
  file(MAKE_DIRECTORY "${_dir}")
  file(COPY "${IS_INPUTS}/tree" DESTINATION "${_dir}")
  if(NOT EXISTS "${_dir}/INSPACE.INI")
    file(COPY "${IS_INPUTS}/INSPACE.INI" DESTINATION "${_dir}")
  endif()
  configure_file("${script}" "${_dir}/script.txt" COPYONLY)
  execute_process(COMMAND ${IS_WINE} "${IS_PROGRAM}" --game "${game}" --script "${_dir}/script.txt" ${ARGN}
                  RESULT_VARIABLE _code OUTPUT_FILE "${_dir}/run.log" ERROR_FILE "${_dir}/run.log" TIMEOUT 150)
  file(STRINGS "${_dir}/run.log" _lines REGEX "debug run: ")
  list(POP_BACK _lines _result)
  message(STATUS "${run}: exit ${_code}, ${_result}")
endmacro()

# Plays `script`; the test fails when the run does not end well.
function(play run script)
  set(_out "${IS_WORK}/${run}")
  start(${run} "${script}" "${IS_ORIGINAL_DIR}"
        --ini "${_out}/INSPACE.INI" --state-log "${_out}/state.log" --record "${_out}/record.txt")
  if(_code EQUAL 10)
    message(FATAL_ERROR "The game did not go the script's way: that needs a look at the script or at the game, and "
                        "says nothing yet of two runs that differ. What the run wrote is in ${_dir}.")
  elseif(NOT _code EQUAL 0)
    message(FATAL_ERROR "The run ${run} did not end well. What it wrote is in ${_dir}.")
  endif()
endfunction()

# Plays the lines `script`, with `ini` as the INI's path in the run's directory; the test fails when the run
# does not end with `code` and a last line that has `piece` in it. ARGN: more of the command line.
function(expect_end run code piece script game ini)
  file(WRITE "${IS_WORK}/${run}.txt" "open-space script 1\n${script}\n")
  start(${run} "${IS_WORK}/${run}.txt" "${game}" --ini "${IS_WORK}/${run}/${ini}" ${ARGN})
  string(FIND "${_result}" "${piece}" _at)
  if(NOT _code EQUAL ${code} OR _at EQUAL -1)
    message(FATAL_ERROR "The run ${run} should have ended with ${code} and \"${piece}\". What it wrote is in ${_dir}.")
  endif()
endfunction()

# Fails when the state log of `run` is not the first run's.
function(expect_same run)
  set(_a "${IS_WORK}/first/state.log")
  set(_b "${IS_WORK}/${run}/state.log")
  if(IS_PYTHON)
    execute_process(COMMAND "${IS_PYTHON}" -I "${IS_COMPARE}" "${_a}" "${_b}"
                    RESULT_VARIABLE _code OUTPUT_VARIABLE _said ERROR_VARIABLE _said)
  else()  # it only says that they differ
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${_a}" "${_b}"
                    RESULT_VARIABLE _code OUTPUT_VARIABLE _said ERROR_VARIABLE _said)
  endif()
  message(STATUS "first and ${run}: ${_said}")
  if(NOT _code EQUAL 0)
    message(FATAL_ERROR "The run ${run} is not the first run over again. The logs are in ${IS_WORK}.")
  endif()
endfunction()

file(REMOVE_RECURSE "${IS_WORK}")
play(first "${IS_INPUTS}/session.txt")
play(second "${IS_INPUTS}/session.txt")
expect_same(second)
play(replay "${IS_WORK}/first/record.txt")
expect_same(replay)

# ---- the ends that are not good (src/debug/result.cpp)
set(_game "${IS_ORIGINAL_DIR}")
set(_ok "set tick 1000\nset tree T \"tree\"\n+0 answer box regenerate-ini with ok")

# The INI: one that is not there, one in the game's directory, one whose saved games lie outside.
expect_end(no-ini 2 "needs a file that exists" "${_ok}\n+1000 end" "${_game}" ABSENT.INI)
set(_copy "${IS_WORK}/game")  # what makes a directory the game's: a refusal that fails harms nothing here
file(GLOB _files "${_game}/*")
foreach(_file IN LISTS _files)
  get_filename_component(_name "${_file}" NAME)
  string(TOUPPER "${_name}" _name)
  if(_name MATCHES "^(INSPACE\\.EXE|ISPACE\\.DLL|IGRAPHIC\\.DLL)$")
    configure_file("${_file}" "${_copy}/${_name}" COPYONLY)
  endif()
endforeach()
expect_end(ini-in-game 2 "does not write in the game directory" "${_ok}\n+1000 end" "${_copy}" ../game/INSPACE.INI)
file(WRITE "${IS_WORK}/saves-outside/INSPACE.INI" "[Inner Space]\nFull=1\nMenu=0\nDrive=T\nPath=C:\\\nGames=..\\X\n")
expect_end(saves-outside 2 "the key Games leaves" "${_ok}\n+1000 end" "${_game}" INSPACE.INI)

# What the run writes: never over the game's files, nor over the script or the INI by another name.
foreach(_switch IN ITEMS state-log record)
  expect_end(${_switch}-in-game 2 "is not written in the game directory" "${_ok}\n+1000 end" "${_copy}" INSPACE.INI
             --${_switch} "${_copy}/IGRAPHIC.DLL")
endforeach()
file(SIZE "${_copy}/IGRAPHIC.DLL" _size)
if(_size LESS 10000)
  message(FATAL_ERROR "A run has written over a file in the game's directory.")
endif()
expect_end(one-file 2 "--ini and --state-log name the same file" "${_ok}\n+1000 end" "${_game}" INSPACE.INI
           --state-log "${IS_WORK}/one-file/inspace.ini")
if(EXISTS "${IS_WORK}/game/INSPACE.INI" OR EXISTS "${IS_WORK}/game/GAMES")
  message(FATAL_ERROR "A run has written in the game's directory.")
endif()

expect_end(check 10 "line 5: state is 0, not 1" "${_ok}\n+3000 check state is 1" "${_game}" INSPACE.INI)
expect_end(stuck 11 "state 0, paused" "${_ok}\n+4000 focus away" "${_game}" INSPACE.INI)
expect_end(limit 12 "limit after 3000 ms" "set limit 3000\n${_ok}\n+9000 end" "${_game}" INSPACE.INI)
expect_end(bad-script 13 "line 6: \"jump\" is no verb" "${_ok}\n+1000 start\n+0 jump" "${_game}" INSPACE.INI)
expect_end(closed 15 "closed after" "${_ok}\n+3000 close now\n+3000 end" "${_game}" INSPACE.INI)
expect_end(unanswered 16 "box regenerate-ini has no answer" "set unanswered stop\n+3000 end" "${_game}" INSPACE.INI)
file(REMOVE_RECURSE "${IS_WORK}")
