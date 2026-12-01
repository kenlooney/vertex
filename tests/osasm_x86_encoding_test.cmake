file(MAKE_DIRECTORY "${WORK_DIR}")
set(source "${WORK_DIR}/input.asm")
set(output "${WORK_DIR}/output.bin")
set(expected "aab02ab3ff80c00580c210f455b42ab52ab62ab72a80c40580c50580c60580c7050ab00aeb0190ebfb")
file(WRITE "${source}" [=[db 0xAA
mov al, (6 * 7)
mov bl, 255
add al, 5
add dl, 0x10
hlt
db 0x55
mov ah, 42
mov ch, 42
mov dh, 42
mov bh, 42
add ah, 5
add ch, 5
add dh, 5
add bh, 5
db ah
mov al, 0Ah
start:
alias: jmp done
nop
done: jmp start
]=])

execute_process(COMMAND "${OSASM}" -i "${source}" -o "${output}" "${X86_PLUGIN}"
  RESULT_VARIABLE result ERROR_VARIABLE error)
if(NOT "${result}" STREQUAL "0")
  message(FATAL_ERROR "Valid x86 assembly failed (${result}): ${error}")
endif()
file(READ "${output}" actual HEX)
if(NOT actual STREQUAL expected)
  message(FATAL_ERROR "Expected ${expected}, got ${actual}")
endif()

string(REPEAT "nop\n" 127 forward_padding)
string(REPEAT "nop\n" 126 backward_padding)
string(REPEAT "90" 253 padding_hex)
string(REPEAT "dq 0\n" 4095 near_padding)
string(REPEAT "00" 65532 near_padding_hex)
set(boundary_source "${WORK_DIR}/jump-boundary.asm")
set(boundary_output "${WORK_DIR}/jump-boundary.bin")
file(WRITE "${boundary_source}"
  "jmp ah\n${forward_padding}ah:\nformat:\n${backward_padding}jmp format\n"
  "jmp near far_forward\n${near_padding}dd 0\ndw 0\ndb 0\nfar_forward:\n"
  "far_backward:\n${near_padding}dd 0\ndb 0\njmp near far_backward\n")
execute_process(COMMAND "${OSASM}" -i "${boundary_source}" -o "${boundary_output}" "${X86_PLUGIN}"
  RESULT_VARIABLE result ERROR_VARIABLE error)
if(NOT "${result}" STREQUAL "0")
  message(FATAL_ERROR "Jump boundary assembly failed (${result}): ${error}")
endif()
file(READ "${boundary_output}" actual HEX)
if(NOT actual STREQUAL "eb7f${padding_hex}eb80e9ff7f${near_padding_hex}e90080")
  message(FATAL_ERROR "Unexpected bytes at the jump displacement limits")
endif()

set(invalid_source "${WORK_DIR}/invalid.asm")
foreach(invalid IN ITEMS "hlt 0" "mov al, bl" "mov eax, 42" "add al, 256" "add al, 1 / 0" "unknown"
    "jmp" "jmp 42" "jmp start, start" "jmp missing" "start:\nstart:"
    "jmp near missing" "jmp near, missing" "jmp near 42"
    "jmp done\n${forward_padding}nop\ndone:" "start:\n${backward_padding}nop\njmp start")
  file(WRITE "${invalid_source}" "mov al, 0\n${invalid}\n")
  execute_process(COMMAND "${OSASM}" -i "${invalid_source}" -o "${output}" "${X86_PLUGIN}"
    RESULT_VARIABLE result ERROR_VARIABLE error)
  if(NOT "${result}" STREQUAL "1")
    message(FATAL_ERROR "Expected rejection of '${invalid}', got ${result}: ${error}")
  endif()
  file(READ "${output}" actual HEX)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Rejected '${invalid}' changed the existing output: ${actual}")
  endif()
endforeach()

set(conditional_output "${WORK_DIR}/invalid-conditional.bin")
file(REMOVE "${conditional_output}")
function(check_conditional_error source_content expected_error)
  file(WRITE "${invalid_source}" "${source_content}")
  execute_process(COMMAND "${OSASM}" -i "${invalid_source}" -o "${conditional_output}" "${X86_PLUGIN}"
    RESULT_VARIABLE result ERROR_VARIABLE error)
  string(FIND "${error}" "${expected_error}" diagnostic)
  if(NOT "${result}" STREQUAL "1" OR EXISTS "${conditional_output}" OR diagnostic EQUAL -1)
    message(FATAL_ERROR "Expected '${expected_error}', got ${result}: ${error}")
  endif()
  message(STATUS "${error}")
endfunction()

check_conditional_error("jz missing\n" ":1:4: Unknown label: missing")
check_conditional_error("jnz far_target\nrepeat 128 db 0\nfar_target:\nnop\n"
  ":1:5: Relative jump out of range for label: far_target")
