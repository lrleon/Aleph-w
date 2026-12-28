# btreepic draws the same tree whatever the numbers that name its nodes are.
# The wide ones have the same low 32 bits, as the addresses of three nodes may
# have: a reader that cuts them takes the three nodes for one.
foreach(_variable EXAMPLE_PATH OUTPUT_PREFIX)
  if(NOT DEFINED ${_variable})
    message(FATAL_ERROR "${_variable} is required")
  endif()
endforeach()

# Writes a tree of three nodes, whose root is `root`, runs btreepic on it and
# leaves in `picture` what it draws, without the comments, which name the files
function(draw name root left right picture)
  set(_input "${OUTPUT_PREFIX}_${name}.Tree")
  set(_output "${OUTPUT_PREFIX}_${name}.eepic")
  file(REMOVE "${_output}")
  file(WRITE "${_input}"
    "start-prefix ${root} ${left} ${right}\n\n"
    "start-infix ${left} ${root} ${right}\n\n"
    "start-key 10 20 30\n")
  execute_process(
    COMMAND "${EXAMPLE_PATH}" -f "${_input}" -o "${_output}"
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE _stderr
  )
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR
      "btreepic failed with ${_result} on ${_input}\n"
      "stdout:\n${_stdout}\n"
      "stderr:\n${_stderr}")
  endif()

  file(STRINGS "${_output}" _lines REGEX "^[^%]")
  set(${picture} "${_lines}" PARENT_SCOPE)
endfunction()

draw(narrow 1 2 3 _narrow)
draw(wide 4294971392 8589938688 12884905984 _wide)

string(REGEX MATCHALL "ellipse{" _nodes "${_narrow}")
list(LENGTH _nodes _num_nodes)
if(NOT _num_nodes EQUAL 3)
  message(FATAL_ERROR "Expected 3 nodes, not ${_num_nodes}:\n${_narrow}")
endif()

if(NOT _wide STREQUAL _narrow)
  message(FATAL_ERROR
    "The tree with wide numbers is another one:\n${_wide}\n"
    "Expected:\n${_narrow}")
endif()
