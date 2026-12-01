file(MAKE_DIRECTORY "${WORK_DIR}")

function(check_memory_error name instruction column diagnostic)
  set(source "${WORK_DIR}/${name}.asm")
  set(output "${WORK_DIR}/${name}.bin")
  file(WRITE "${source}" "code32\n${instruction}\n")
  file(REMOVE "${output}")

  execute_process(COMMAND "${OSASM}" -i "${source}" -o "${output}" "${X86_PLUGIN}"
    RESULT_VARIABLE result ERROR_VARIABLE error)
  string(FIND "${error}" ":${column}: ${diagnostic}" location)
  if(NOT result STREQUAL "1" OR EXISTS "${output}" OR location EQUAL -1)
    message(FATAL_ERROR "Expected rejection of '${instruction}', got ${result}: ${error}")
  endif()
  message(STATUS "${error}")
endfunction()

check_memory_error(missing-bracket "mov eax, [ebx" "2:10"
  "Expected a memory operand")
check_memory_error(invalid-scale "mov eax, [ebx+ecx*3]" "2:19"
  "Memory index scale must be 1, 2, 4, or 8")
check_memory_error(wrong-base "mov eax, [rbx]" "2:10"
  "Unsupported instruction or operands")
check_memory_error(trailing-token "mov eax, [ebx] 4" "2:10"
  "Expected a memory operand")
