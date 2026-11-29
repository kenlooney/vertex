file(MAKE_DIRECTORY "${WORK_DIR}")
set(source "${WORK_DIR}/invalid.asm")
set(output "${WORK_DIR}/output.bin")

function(check_rejection assembly expected_error)
  file(WRITE "${source}" "${assembly}\n")
  execute_process(
    COMMAND "${OSASM}" -i "${source}" -o "${output}" "${X86_PLUGIN}"
    RESULT_VARIABLE result
    ERROR_VARIABLE error)
  string(STRIP "${error}" error)
  string(FIND "${error}" "${expected_error}" match)
  if(NOT "${result}" STREQUAL "1" OR match EQUAL -1)
    message(FATAL_ERROR "Expected '${expected_error}' for '${assembly}', got (${result}): ${error}")
  endif()
  message(STATUS "${error}")
endfunction()

foreach(directive IN ITEMS code16 code32 code64)
  check_rejection("${directive} 1" "The '${directive}' directive does not take any operands.")
endforeach()

foreach(directive IN ITEMS code32 code64)
  message(STATUS "Trying a far jump under ${directive}")
  check_rejection("${directive}\njmp far 0x1234:0x5678" "The selected CPU cannot encode a far jump")
endforeach()
