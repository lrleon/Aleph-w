# btreepic draws the same tree whatever the numbers that name its nodes are.
# The wide ones have the same low 32 bits, as the addresses of three nodes may
# have, and the unsigned ones are greater than any signed one: a reader that
# cuts them takes the three nodes for one. A node has a distance line beside it
# only if the file asks for one.
foreach(_variable EXAMPLE_PATH OUTPUT_PREFIX)
  if(NOT DEFINED ${_variable})
    message(FATAL_ERROR "${_variable} is required")
  endif()
endforeach()

# Writes a tree of three nodes, whose root is `root`, and the options that come
# after `picture`; runs btreepic on it, and leaves in `picture` what it draws,
# without the comments, which name the files
function(draw name root left right picture)
  set(_input "${OUTPUT_PREFIX}_${name}.Tree")
  set(_output "${OUTPUT_PREFIX}_${name}.eepic")
  file(REMOVE "${_output}")
  file(WRITE "${_input}"
    "start-prefix ${root} ${left} ${right}\n\n"
    "start-infix ${left} ${root} ${right}\n\n"
    "start-key 10 20 30\n\n"
    ${ARGN})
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
draw(unsigned 9223372036854775809 9223372036854775811 18446744073709551614 _unsigned)

string(REGEX MATCHALL "ellipse{" _nodes "${_narrow}")
list(LENGTH _nodes _num_nodes)
if(NOT _num_nodes EQUAL 3)
  message(FATAL_ERROR "Expected 3 nodes, not ${_num_nodes}:\n${_narrow}")
endif()

foreach(_numbers wide unsigned)
  if(NOT _${_numbers} STREQUAL _narrow)
    message(FATAL_ERROR
      "The tree with ${_numbers} numbers is another one:\n${_${_numbers}}\n"
      "Expected:\n${_narrow}")
  endif()
endforeach()

# The first leaf as a rectangle of four nodes, without and with a line that
# says its height, on each side
draw(plain 1 2 3 _plain "RECTANGLE 0 4\n")
foreach(_side L R)
  draw(line_${_side} 1 2 3 _line "RECTANGLE 0 4\n" "DISTANCE 0 \"h+1\" ${_side} 0 0\n")
  string(FIND "${_line}" "{h+1}" _label)
  if(_label EQUAL -1)
    message(FATAL_ERROR "The distance line on ${_side} has no label:\n${_line}")
  endif()

  string(REGEX MATCHALL "path[(]" _line_paths "${_line}")
  string(REGEX MATCHALL "path[(]" _plain_paths "${_plain}")
  list(LENGTH _line_paths _with)
  list(LENGTH _plain_paths _without)
  if(NOT _with GREATER _without)
    message(FATAL_ERROR
      "There is no distance line on ${_side}: ${_with} paths, and ${_without} without it")
  endif()
endforeach()
