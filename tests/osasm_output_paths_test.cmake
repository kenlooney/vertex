file(MAKE_DIRECTORY "${WORK_DIR}")
set(source "${WORK_DIR}/source.asm")
set(data "${WORK_DIR}/data.inc")
set(comment "${WORK_DIR}/comment.inc")
set(binary "${WORK_DIR}/output.bin")
set(map "${WORK_DIR}/output.csv")

file(WRITE "${source}" "include 'data.inc'\ninclude 'comment.inc'\nnop\n")
file(WRITE "${data}" "db 42\n")
file(WRITE "${comment}" "; This include generates no debug-map records.\n")
file(WRITE "${binary}" "previous binary")
file(WRITE "${map}" "previous map")

set(protected_files "${source}" "${data}" "${comment}" "${binary}" "${map}")
foreach(path IN LISTS protected_files)
  file(SHA256 "${path}" hash)
  list(APPEND original_hashes "${hash}")
endforeach()

function(check_conflict binary_path map_path output_kind source_name)
  set(map_argument)
  if(NOT map_path STREQUAL "")
    set(map_argument "--debug-map=${map_path}")
  endif()
  execute_process(
    COMMAND "${OSASM}" -i "${source}" -o "${binary_path}" "${X86_PLUGIN}" ${map_argument}
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE result ERROR_VARIABLE error)
  if(NOT result STREQUAL "1" OR
     NOT error MATCHES "${output_kind} path conflicts with source file: .*${source_name}")
    message(FATAL_ERROR "Expected ${output_kind} conflict for ${source_name} (${result}): ${error}")
  endif()
  message(STATUS "${error}")
  foreach(path original_hash IN ZIP_LISTS protected_files original_hashes)
    file(SHA256 "${path}" actual_hash)
    if(NOT actual_hash STREQUAL original_hash)
      message(FATAL_ERROR "Conflict changed ${path}")
    endif()
  endforeach()
endfunction()

check_conflict("${source}" "" "Binary output" "source[.]asm")
check_conflict("./data.inc" "" "Binary output" "data[.]inc")
check_conflict("${comment}" "${map}" "Binary output" "comment[.]inc")
check_conflict("${binary}" "${source}" "Debug map" "source[.]asm")
check_conflict("${binary}" "${data}" "Debug map" "data[.]inc")
check_conflict("${binary}" "${comment}" "Debug map" "comment[.]inc")

set(hard_link "${WORK_DIR}/source-hardlink.asm")
file(REMOVE "${hard_link}")
file(CREATE_LINK "${source}" "${hard_link}" RESULT link_result)
if(link_result STREQUAL "0")
  check_conflict("${hard_link}" "${map}" "Binary output" "source[.]asm")
  check_conflict("${binary}" "${hard_link}" "Debug map" "source[.]asm")
else()
  message(STATUS "Hard-link check skipped: ${link_result}")
endif()

set(symbolic_link "${WORK_DIR}/include-symlink.inc")
file(REMOVE "${symbolic_link}")
file(CREATE_LINK "${comment}" "${symbolic_link}" SYMBOLIC RESULT link_result)
if(link_result STREQUAL "0")
  check_conflict("${symbolic_link}" "" "Binary output" "comment[.]inc")
  check_conflict("${binary}" "${symbolic_link}" "Debug map" "comment[.]inc")
else()
  message(STATUS "Symbolic-link check skipped: ${link_result}")
endif()

if(WIN32 AND EXISTS "${WORK_DIR}/SOURCE.ASM")
  check_conflict("${WORK_DIR}/SOURCE.ASM" "${map}" "Binary output" "source[.]asm")
endif()

execute_process(
  COMMAND "${OSASM}" -i "${source}" -o "${binary}" "${X86_PLUGIN}" "--debug-map=${map}"
  WORKING_DIRECTORY "${WORK_DIR}"
  RESULT_VARIABLE result ERROR_VARIABLE error)
file(READ "${binary}" bytes HEX)
file(READ "${map}" records)
if(NOT result STREQUAL "0" OR NOT bytes STREQUAL "2a90" OR
   NOT records MATCHES "kind,address,length,name,file,line,column")
  message(FATAL_ERROR "Assembly with separate output paths failed (${result}): ${error}")
endif()
message(STATUS "Assembly with separate output paths produced ${bytes} and a debug map")
