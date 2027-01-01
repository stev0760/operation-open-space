# The determinism test of the debug mode (ADR 0018 decision 5), run by CTest in every Windows build:
#
#   cmake -DIS_PROGRAM=<inspace.exe> -DIS_ORIGINAL_DIR=<the game's files> -DIS_INPUTS=<tests/debug>
#         -DIS_WORK=<a directory of the test's own> [-DIS_WINE=<wine> -DIS_PREFIX=<Wine prefix>]
#         [-DIS_PYTHON=<python3> -DIS_COMPARE=<compare_state_logs.py> -DIS_SOAK_LOG=<soak_log.py>]
#         -P tests/debug_run_test.cmake
#
# The program plays tests/debug/session.txt twice, each time in a directory of its own with fresh copies
# of the inputs (a run changes its INI and leaves saves), and then the record of the first run. The three
# state logs must be the same: the World's digest at every frame and at every wave's end. The same with
# tests/debug/strategy.txt and action.txt, ten and five minutes of the drivers that play whole games; in
# their logs the soak's reader must find what it counts. The same with race.txt, a race from Navigation to the
# debriefing behind its finish. All check the World's invariants at every frame.
# After them come the scripts that each pin one fault of the game, the trial's day, and short runs that must not
# end well, each with its exit code and a piece of its last line. A pass deletes what the runs wrote; after a
# failure it stays in IS_WORK. Without the game's files the test is skipped.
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

# Fails when no line of the log of `run` matches `pattern`: the game's rules have changed, and the script no
# longer reaches what it is for.
function(expect_line run pattern)
  file(STRINGS "${IS_WORK}/${run}/run.log" _lines REGEX "${pattern}")
  if(NOT _lines)
    message(FATAL_ERROR "The run ${run} ended well, but its log has no line \"${pattern}\": the script needs another "
                        "start tick, as its comment says.")
  endif()
endfunction()

# Fails when a briefing of `run` was shown under another number than a seed. The briefing draws none, so the first digest
# of its frames, the generator, holds what the repaint before it was seeded with: a word of 16 bits. Without the paint
# that a closed window or dialog asks for, or with one too many or too few, it does not (src/shell/repaint_flag.h).
function(expect_seeded_briefings run)
  set(_log "${IS_WORK}/${run}/state.log")
  file(STRINGS "${_log}" _seeded REGEX "^f [0-9]+ [0-9]+ 3 0000")
  file(STRINGS "${_log}" _others REGEX "^f [0-9]+ [0-9]+ 3 (000[^0]|00[^0]|0[^0]|[^0])")
  if(NOT _seeded OR _others)
    message(FATAL_ERROR "The briefings of ${run} do not all begin with a seed of the generator: ${_others}")
  endif()
endfunction()

# Fails when no frame of `run` in `state`, whose frames draw no number, stands on the seed `digest`, the tick at which a
# dialog closed.
function(expect_seed run state digest)
  file(STRINGS "${IS_WORK}/${run}/state.log" _lines REGEX "^f [0-9]+ [0-9]+ ${state} ${digest} ")
  if(NOT _lines)
    message(FATAL_ERROR "No dialog has seeded the generator with ${digest} in state ${state} of the run ${run}.")
  endif()
endfunction()

# Fails when the first frame of `run` in `state` after one of another state does not stand on the seed `digest`.
function(expect_seed_first run state digest)
  file(STRINGS "${IS_WORK}/${run}/state.log" _lines REGEX "^f ")
  set(_before ${state})
  foreach(_line IN LISTS _lines)
    string(REGEX MATCH "^f [0-9]+ [0-9]+ ([0-9]+) ([0-9a-f]+)" _frame "${_line}")
    if(CMAKE_MATCH_1 EQUAL state AND NOT _before EQUAL state)
      if(CMAKE_MATCH_2 STREQUAL digest)
        return()
      endif()
      message(FATAL_ERROR "State ${state} of the run ${run} does not begin with the seed ${digest}: ${_frame}")
    endif()
    set(_before ${CMAKE_MATCH_1})
  endforeach()
  message(FATAL_ERROR "The run ${run} does not come back to state ${state}.")
endfunction()

# Plays `script` once more without the keys of its lines `KEY` (ARGN), which a dialog's 500 ms must have dropped in
# the run `first`: the two state logs must be equal.
function(expect_dropped_keys first script)
  file(READ "${script}" _script)
  foreach(_key IN LISTS ARGN)
    string(REPLACE "${_key}" "note \"no key\"" _script "${_script}")
  endforeach()
  file(WRITE "${IS_WORK}/${first}-without.txt" "${_script}")
  play(${first}-without "${IS_WORK}/${first}-without.txt")
  expect_same(${first} ${first}-without)
endfunction()

# Fails when the first frame of the wave of `run` from `tick` on does not hold a number that a few draws of the generator
# (src/shell/rng.h) give from the seed `tick`.
function(expect_seed_in_wave run tick)
  file(STRINGS "${IS_WORK}/${run}/state.log" _lines REGEX "^f [0-9]+ [0-9]+ 1 ")
  foreach(_line IN LISTS _lines)
    string(REGEX MATCH "^f [0-9]+ ([0-9]+) 1 ([0-9a-f]+)" _frame "${_line}")
    if(CMAKE_MATCH_1 GREATER_EQUAL tick)
      break()
    endif()
  endforeach()
  math(EXPR _held "0x${CMAKE_MATCH_2}")
  set(_state ${tick})
  foreach(_draw RANGE 100)
    if(_state EQUAL _held)
      return()
    endif()
    math(EXPR _state "(${_state} * 214013 + 2531011) & 0xffffffff")
  endforeach()
  message(FATAL_ERROR "No dialog has seeded the generator at the tick ${tick} in the wave of ${run}: ${_frame}")
endfunction()

# Fails when the soak does not find in the log of `run`, which plays whole waves, what it counts there: a line
# that it goes by has other words now.
function(expect_read run)
  if(NOT IS_PYTHON)
    return()
  endif()
  execute_process(COMMAND "${IS_PYTHON}" -I "${IS_SOAK_LOG}" "${IS_WORK}/${run}/run.log"
                  RESULT_VARIABLE _code OUTPUT_VARIABLE _facts ERROR_VARIABLE _facts)
  if(NOT _code EQUAL 0)
    message(FATAL_ERROR "The log of ${run} is not read: ${_facts}")
  endif()
  string(JSON _outcome GET "${_facts}" result 0)
  string(JSON _edition TYPE "${_facts}" edition)
  string(JSON _waves GET "${_facts}" waves)
  string(JSON _games GET "${_facts}" games)
  string(JSON _captured GET "${_facts}" captured)
  string(JSON _unknown ERROR_VARIABLE _none TYPE "${_facts}" kinds "?")
  string(JSON _asked ERROR_VARIABLE _missing GET "${_facts}" questions "dialog 321")
  string(JSON _states GET "${_facts}" states)
  string(REGEX REPLACE "[^0-9]+" "," _states "${_states}")
  message(STATUS "${run} as the soak reads it: ${_waves} waves, ${_games} games, ${_captured} icons, states ${_states}")
  if(NOT _outcome STREQUAL "ended" OR NOT _edition STREQUAL "NUMBER" OR _waves LESS 2 OR _games LESS 1
     OR _captured LESS 1 OR NOT _none OR _missing OR NOT _states MATCHES ",0,1,2,3,")
    message(FATAL_ERROR "tools/debug/soak_log.py does not find in the log of ${run} what is there: ${_facts}")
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

# Fails when the state log of `run` is not that of `first`.
function(expect_same first run)
  set(_a "${IS_WORK}/${first}/state.log")
  set(_b "${IS_WORK}/${run}/state.log")
  if(IS_PYTHON)
    execute_process(COMMAND "${IS_PYTHON}" -I "${IS_COMPARE}" "${_a}" "${_b}"
                    RESULT_VARIABLE _code OUTPUT_VARIABLE _said ERROR_VARIABLE _said)
  else()  # it only says that they differ
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${_a}" "${_b}"
                    RESULT_VARIABLE _code OUTPUT_VARIABLE _said ERROR_VARIABLE _said)
  endif()
  message(STATUS "${first} and ${run}: ${_said}")
  if(NOT _code EQUAL 0)
    message(FATAL_ERROR "The run ${run} is not the run ${first} over again. The logs are in ${IS_WORK}.")
  endif()
endfunction()

file(REMOVE_RECURSE "${IS_WORK}")
foreach(_run IN ITEMS action action-again action-replay)  # in Action mode, with a joystick
  file(WRITE "${IS_WORK}/${_run}/INSPACE.INI"
       "[Inner Space]\nFull=1\nMenu=0\nDrive=T\nPath=\nSoundSystem=3\nMusic=1\nThePlayer=PILOT\nPlayMode=0\nJoyStick=1\n")
endforeach()
foreach(_script IN ITEMS session strategy action race)
  play(${_script} "${IS_INPUTS}/${_script}.txt")
  play(${_script}-again "${IS_INPUTS}/${_script}.txt")
  expect_same(${_script} ${_script}-again)
  play(${_script}-replay "${IS_WORK}/${_script}/record.txt")
  expect_same(${_script} ${_script}-replay)
endforeach()
expect_read(strategy)
expect_read(action)
expect_line(race "note: race: over: course 0: finished, place 1 after ")
expect_seeded_briefings(session)
expect_seeded_briefings(strategy)
expect_seeded_briefings(action)
expect_seeded_briefings(race)

# ---- the scripts that pin a fault
file(WRITE "${IS_WORK}/call-in/INSPACE.INI"
     "[Inner Space]\nFull=1\nMenu=0\nDrive=T\nPath=\nSoundSystem=3\nMusic=1\nThePlayer=PILOT\nComplex=3\nPlayMode=1\n")
play(call-in "${IS_INPUTS}/call-in.txt")
expect_line(call-in "seg14:0x0\\([0-9]+\\) wave 2: 5 ships")
play(no-defenders "${IS_INPUTS}/no-defenders.txt")
expect_line(no-defenders "a defender launch into a record that the load has not made is refused")
file(WRITE "${IS_WORK}/minimised/INSPACE.INI"
     "[Inner Space]\nFull=0\nMenu=0\nDrive=T\nPath=\nThePlayer=PILOT\nPlayMode=1\nStratAsk=11\n")
play(minimised "${IS_INPUTS}/minimised.txt")
play(new-body "${IS_INPUTS}/new-body.txt")
# 960 is what the ship had at the last wave's end; the dead ship and a full tank have 1320.
expect_line(new-body "seg16:0x5f78 ship 0: the new body TRANSFORMER, fuel 960, side 33")
expect_line(new-body "state 2: the ships' lines: .* THE [A-Z]")  # a ship with its name
file(WRITE "${IS_WORK}/half-zoom/INSPACE.INI"
     "[Inner Space]\nFull=1\nMenu=0\nDrive=T\nPath=\nSoundSystem=3\nMusic=1\nThePlayer=PILOT\nSize=0\nSetSize=0\n")
play(half-zoom "${IS_INPUTS}/half-zoom.txt")
file(WRITE "${IS_WORK}/race-wide/INSPACE.INI"
     "[Inner Space]\nFull=1\nMenu=0\nDrive=T\nPath=\nSoundSystem=3\nMusic=1\nThePlayer=PILOT\nSize=0\nSetSize=0\n")
play(race-wide "${IS_INPUTS}/race-wide.txt")
file(WRITE "${IS_WORK}/race-small/INSPACE.INI"
     "[Inner Space]\nFull=1\nMenu=0\nDrive=T\nPath=\nSoundSystem=3\nMusic=1\nThePlayer=PILOT\nSize=2\nSetSize=2\n")
play(race-small "${IS_INPUTS}/race-small.txt")
expect_line(race-small "note: race: over: course 0: finished, place ")
play(closed-dialog "${IS_INPUTS}/closed-dialog.txt")
expect_seed(closed-dialog 3 00002710)  # tick 10000, Options cancelled
expect_seed(closed-dialog 3 00002ee0)  # tick 12000, Options accepted
expect_seed_in_wave(closed-dialog 20000)  # Options cancelled
expect_seed_in_wave(closed-dialog 23000)  # the message box of F12 answered with No
play(key-hold "${IS_INPUTS}/key-hold.txt")
expect_dropped_keys(key-hold "${IS_INPUTS}/key-hold.txt" "key up enter")
# Tick 14760, the accepted abort: its paint in the wave seeds, and the next paint, the title's first, is left out.
expect_seed_first(key-hold 0 000039a8)
play(dialog-ends "${IS_INPUTS}/dialog-ends.txt")
expect_dropped_keys(dialog-ends "${IS_INPUTS}/dialog-ends.txt" "key up enter" "key up f12")
expect_seed_in_wave(dialog-ends 26000)  # the dialog "Resizing graphics"
file(WRITE "${IS_WORK}/wide-window/INSPACE.INI"
     "[Inner Space]\nFull=0\nMenu=0\nDrive=T\nPath=\nSoundSystem=3\nMusic=1\nThePlayer=PILOT\nSize=1\nSetSize=1\n")
play(wide-window "${IS_INPUTS}/wide-window.txt")
expect_line(wide-window "state 1 -> 6 at tick 25065")

# ---- the trial's day: the script's, and the command line's, which wins
play(trial "${IS_INPUTS}/trial.txt")
expect_line(trial "the edition check takes day 14 of the trial")
start(trial-over "${IS_INPUTS}/trial.txt" "${IS_ORIGINAL_DIR}" --ini "${IS_WORK}/trial-over/INSPACE.INI" --trial-day 15)
if(NOT _code EQUAL 10 OR NOT _result MATCHES "edition")
  message(FATAL_ERROR "With --trial-day 15 the trial is over and the script's check of the edition fails; "
                      "the run ended otherwise: exit ${_code}, ${_result}. What it wrote is in ${_dir}.")
endif()
expect_line(trial-over "the edition check takes day 15 of the trial")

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

# A World that breaks an invariant. The game's rules keep them all, so the INI has a PlayMode that New Game's
# list does not hold: its OK stores -1, as the original's does (src/dialogs/hooks.cpp).
file(WRITE "${IS_WORK}/broken/INSPACE.INI" "[Inner Space]\nFull=1\nMenu=0\nDrive=T\nPath=\nThePlayer=PILOT\nPlayMode=9\n")
string(CONCAT _new_game "+0 answer dialog 267 with press 1\n+0 answer box command-mode with yes\n"
              "+0 answer dialog 321 with press 1\n+3000 tap esc\n+1000 end")
expect_end(broken 17 "play-mode: DGROUP:0x9134 is -1, outside 0 ... 4" "set invariants on\n${_ok}\n${_new_game}"
           "${_game}" INSPACE.INI --state-log "${IS_WORK}/broken/state.log")
file(STRINGS "${IS_WORK}/broken/state.log" _lines REGEX "^[be] ")
if(NOT _lines MATCHES "^b play-mode [0-9]+ [0-9]+ -1 -1;e broken [0-9]+ [0-9]+$")
  message(FATAL_ERROR "The state log does not end with the invariant that did not hold: ${_lines}")
endif()
file(REMOVE_RECURSE "${IS_WORK}")
