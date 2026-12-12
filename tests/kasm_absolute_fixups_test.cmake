file(MAKE_DIRECTORY "${WORK_DIR}")
set(output "${WORK_DIR}/output.bin")
set(fixture "${WORK_DIR}/fixture.asm")

function(check_output source expected)
  execute_process(COMMAND "${KASM}" -i "${source}" -o "${output}" "${X86_PLUGIN}"
    RESULT_VARIABLE result ERROR_VARIABLE error)
  if(NOT "${result}" STREQUAL "0")
    message(FATAL_ERROR "Assembly failed for ${source} (${result}): ${error}")
  endif()
  file(READ "${output}" actual HEX)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Unexpected bytes for ${source}: ${actual}")
  endif()
endfunction()

string(REPEAT "00" 48 before_gdt)
string(REPEAT "00" 18 before_entry)
string(REPEAT "00" 24 before_vector_3)
string(REPEAT "00" 16 before_vector_6)
string(REPEAT "00" 268 before_signature)
string(CONCAT boot
  "fab800008ed88ec08ed0bc007c0f0116687c0f01e083c8010f01f0ea807c0800"
  "${before_gdt}0000000000000000ffff0000009acf00ffff00000092cf001700507c0000"
  "${before_entry}b8100000008ed88ec08ed0bc007c00000f011dec7c0000cd03"
  "b052e6e9b010e6f4f4ebfd"
  "60b049e6e961cff4ebfd"
  "b055e6e9ebe9"
  "${before_vector_3}a47c0800008e0000"
  "${before_vector_6}ae7c0800008e0000"
  "3700b47c0000"
  "${before_signature}55aa")
check_output("${SOURCE}" "${boot}")
message(STATUS "os32: 512 bytes, LIDT 0F 01 1D EC 7C 00 00, INT 3 CD 03, signature 55 AA")
message(STATUS "os32: vector 3 gate A4 7C 08 00 00 8E 00 00, vector 6 gate AE 7C 08 00 00 8E 00 00")
message(STATUS "os32: IDTR 37 00 B4 7C 00 00")

file(WRITE "${fixture}" "format raw\norg 0x80\ncode16\nlgdt [target]\nlidt [target]\n"
  "jmp far 8:target\ndb target\ndw target\ndd target\ndq target\ntarget:\nnop\n")
check_output("${fixture}" "0f01169e000f011e9e00ea9e0008009e9e009e0000009e0000000000000090")

file(WRITE "${fixture}" "format raw\norg 0x12345000\ncode32\nlgdt [target]\nlidt [target]\n"
  "jmp far 0x18:target\ncode16\ntarget:\nnop\n")
set(wide "0f0115155034120f011d15503412ea15503412180090")
check_output("${fixture}" "${wide}")
message(STATUS "code32 far jump to a label across a mode switch: EA 15 50 34 12 18 00")

function(check_rejection contents diagnostic)
  file(WRITE "${fixture}" "${contents}")
  execute_process(COMMAND "${KASM}" -i "${fixture}" -o "${output}" "${X86_PLUGIN}"
    RESULT_VARIABLE result ERROR_VARIABLE error)
  string(FIND "${error}" "${diagnostic}" match)
  file(READ "${output}" actual HEX)
  if(NOT "${result}" STREQUAL "1" OR match EQUAL -1 OR NOT actual STREQUAL wide)
    message(FATAL_ERROR "Expected '${diagnostic}' and preserved output, got (${result}): ${error}")
  endif()
  message(STATUS "${error}")
endfunction()

check_rejection("lgdt [missing]\n" ":1:7: Unknown label: missing")
check_rejection("jmp far 8:missing\n" ":1:11: Unknown label: missing")
check_rejection("dd missing\n" ":1:4: Unknown label: missing")
check_rejection("format raw\norg 0x100\ndb target\ntarget:\nnop\n"
  ":3:4: Absolute address out of range for label: target")
check_rejection("format raw\norg 0x10000\njmp far 8:target\ntarget:\nnop\n"
  ":3:11: Absolute address out of range for label: target")
check_rejection("format raw\norg 0x100000000\ncode32\njmp far 8:target\ntarget:\nnop\n"
  ":4:11: Absolute address out of range for label: target")
check_rejection("format raw\norg 0x100000000\ncode32\nlidt [target]\ntarget:\nnop\n"
  ":4:7: Absolute address out of range for label: target")
