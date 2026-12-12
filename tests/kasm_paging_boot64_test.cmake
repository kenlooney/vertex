if(QEMU)
  string(APPEND WORK_DIR "/qemu")
endif()
file(MAKE_DIRECTORY "${WORK_DIR}")

function(assemble name expected_size hex_output)
  set(binary "${WORK_DIR}/${name}.bin")
  execute_process(
    COMMAND "${KASM}" -i "${EXAMPLES_DIR}/${name}.asm" -o "${binary}" "${X86_PLUGIN}"
    RESULT_VARIABLE result ERROR_VARIABLE error)
  if(NOT "${result}" STREQUAL "0")
    message(FATAL_ERROR "Assembly failed for ${name} (${result}): ${error}")
  endif()
  file(SIZE "${binary}" size)
  if(NOT size EQUAL expected_size)
    message(FATAL_ERROR "Expected ${name}.bin to contain ${expected_size} bytes, got ${size}")
  endif()
  file(READ "${binary}" hex HEX)
  set("${hex_output}" "${hex}" PARENT_SCOPE)
endfunction()

function(check_bytes hex_variable offset expected description)
  math(EXPR start "2 * ${offset}")
  string(LENGTH "${expected}" length)
  string(SUBSTRING "${${hex_variable}}" "${start}" "${length}" actual)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "${description} at ${offset}: expected ${expected}, got ${actual}")
  endif()
  string(REGEX MATCHALL ".." bytes "${actual}")
  list(JOIN bytes " " display)
  string(TOUPPER "${display}" display)
  message(STATUS "${description}: ${display}")
endfunction()

assemble(paging_boot64 512 boot)
assemble(paging64 12288 tables)
check_bytes(boot 0x68 "ffff0000009aaf001f00507c0000" "64-bit code descriptor and GDTR")
check_bytes(boot 0x90 "0f20e00d200000000f22e0b8001000000f22d8b9800000c00f320d000100000f300f20c00d000000800f22c0"
  "PAE, PML4, EFER and paging activation")
check_bytes(boot 0xBC "eac37c00001800" "Far jump to 0x18:0x7CC3")
check_bytes(boot 0xC3 "48bf00800b000000000048b9f40100000000000048b8201f201f201f201ffcf348ab"
  "64-bit VGA fill")
check_bytes(boot 510 "55aa" "Boot signature")
check_bytes(tables 0 "0320000000000000" "PML4 entry 0")
check_bytes(tables 4096 "0330000000000000" "PDPT entry 0")
check_bytes(tables 8192 "83000000000000008300200000000000" "First two 2 MiB mappings")
check_bytes(tables 12280 "8300e03f00000000" "Last 2 MiB mapping")

if(QEMU)
  set(debug_log "${WORK_DIR}/debug.log")
  file(REMOVE "${debug_log}")
  execute_process(COMMAND "${QEMU}" -drive "format=raw,file=paging_boot64.bin"
    -device "loader,file=paging64.bin,addr=0x1000,force-raw=on"
    -display none -serial none -monitor none -debugcon "file:debug.log"
    -global isa-debugcon.iobase=0xe9
    -device "isa-debug-exit,iobase=0xf4,iosize=0x04" -no-reboot
    WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE result ERROR_VARIABLE error TIMEOUT 15)
  if(NOT "${result}" STREQUAL "33")
    message(FATAL_ERROR "Expected QEMU exit status 33, got ${result}: ${error}")
  endif()
  file(READ "${debug_log}" debug_bytes HEX)
  if(NOT debug_bytes STREQUAL "5047")
    message(FATAL_ERROR "Expected PG after the 64-bit VGA fill, got ${debug_bytes}")
  endif()
  message(STATUS "QEMU debug bytes: 50 47 (PG), exit status: ${result}")
endif()
