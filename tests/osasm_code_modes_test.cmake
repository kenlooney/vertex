execute_process(
  COMMAND "${OSASM}" -i "${SOURCE}" -o "${OUTPUT}" "${X86_PLUGIN}"
  RESULT_VARIABLE result
  ERROR_VARIABLE error)
if(NOT "${result}" STREQUAL "0")
  message(FATAL_ERROR "Code mode example failed (${result}): ${error}")
endif()

file(READ "${OUTPUT}" actual HEX)
string(TOUPPER "${actual}" uppercase_hex)
string(REGEX MATCHALL "[0-9A-F][0-9A-F]" bytes "${uppercase_hex}")
list(JOIN bytes " " formatted_bytes)
message(STATUS "Produced bytes: ${formatted_bytes}")

if(NOT actual STREQUAL "e91000e9f8ffffff01ea78563412e9edffffff90")
  message(FATAL_ERROR "Expected E9 10 00 E9 F8 FF FF FF 01 EA 78 56 34 12 E9 ED FF FF FF 90")
endif()
