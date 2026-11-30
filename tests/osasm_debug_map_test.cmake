file(MAKE_DIRECTORY "${WORK_DIR}")
set(source "${EXAMPLES_DIR}/debug_map.asm")
set(included "${EXAMPLES_DIR}/lib/debug,labels.inc")
set(output "${WORK_DIR}/mapped.bin")
set(plain "${WORK_DIR}/plain.bin")
set(map "${WORK_DIR}/debug.csv")

execute_process(
  COMMAND "${OSASM}" -i "${source}" -o "${output}" "${X86_PLUGIN}" "--debug-map=${map}"
  RESULT_VARIABLE result ERROR_VARIABLE error)
if(NOT "${result}" STREQUAL "0")
  message(FATAL_ERROR "Assembly with a debug map failed (${result}): ${error}")
endif()
execute_process(
  COMMAND "${OSASM}" -i "${source}" -o "${plain}" "${X86_PLUGIN}"
  RESULT_VARIABLE result ERROR_VARIABLE error)
if(NOT "${result}" STREQUAL "0")
  message(FATAL_ERROR "Plain assembly failed (${result}): ${error}")
endif()

file(READ "${output}" mapped_hex HEX)
file(READ "${plain}" plain_hex HEX)
if(NOT mapped_hex STREQUAL "eb02010290" OR NOT mapped_hex STREQUAL plain_hex)
  message(FATAL_ERROR "Expected EB 02 01 02 90 with and without the map. Got ${mapped_hex} and ${plain_hex}")
endif()
message(STATUS "Produced bytes: EB 02 01 02 90")

file(READ "${map}" actual_csv)
message(STATUS "Debug map:\n${actual_csv}")
string(REPLACE "\\" "/" normalized_csv "${actual_csv}")
string(CONCAT expected_csv
  "kind,address,length,name,file,line,column\n"
  "bytes,0,2,,${source},2,5\n"
  "bytes,2,2,,\"${included}\",3,5\n"
  "bytes,4,1,,${source},5,5\n"
  "symbol,0,0,start,${source},1,1\n"
  "symbol,2,0,data_start,\"${included}\",1,1\n"
  "symbol,2,0,data_alias,\"${included}\",2,1\n"
  "symbol,4,0,finish,${source},4,1\n")
if(NOT normalized_csv STREQUAL expected_csv)
  message(FATAL_ERROR "Unexpected debug map. Expected:\n${expected_csv}")
endif()

execute_process(
  COMMAND "${OSASM}" -i "${source}" -o "${output}" "${X86_PLUGIN}" "--debug-map=${output}"
  RESULT_VARIABLE result ERROR_VARIABLE error)
file(READ "${output}" after_rejection HEX)
if(NOT "${result}" STREQUAL "1" OR NOT error MATCHES "distinct output path" OR
   NOT after_rejection STREQUAL mapped_hex)
  message(FATAL_ERROR "Expected the assembler to reject a map sharing the binary path: ${error}")
endif()

execute_process(
  COMMAND "${OSASM}" -i "${source}" -o "${output}" "${X86_PLUGIN}" "--debug-map=${WORK_DIR}"
  RESULT_VARIABLE result ERROR_VARIABLE error)
if(NOT "${result}" STREQUAL "1" OR NOT error MATCHES "Failed to open debug map")
  message(FATAL_ERROR "Expected a debug map open error, got (${result}): ${error}")
endif()
