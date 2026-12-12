set(EXAMPLES_DIR ${CMAKE_SOURCE_DIR}/examples)

add_executable(pluginloader_test pluginloader_test.cpp)
target_link_libraries(pluginloader_test PRIVATE vertex ${CMAKE_DL_LIBS})
add_dependencies(pluginloader_test example_cpu example_language)
add_test(NAME pluginloader_test COMMAND pluginloader_test
  $<TARGET_FILE:example_cpu> $<TARGET_FILE:example_language> $<TARGET_FILE:vertex>)

add_executable(kasm_grammar_test kasm_grammar_test.cpp)
target_link_libraries(kasm_grammar_test kasmlang)
add_test(NAME kasm_grammar_test COMMAND kasm_grammar_test "${EXAMPLES_DIR}/test.asm")

add_executable(kasm_tokens_test kasm_grammar_test.cpp)
target_link_libraries(kasm_tokens_test kasmlang)
add_test(NAME kasm_tokens_test COMMAND kasm_tokens_test "${EXAMPLES_DIR}/identifier.asm")

add_executable(kasm_numbers_test kasm_grammar_test.cpp)
target_link_libraries(kasm_numbers_test kasmlang)
add_test(NAME kasm_numbers_test COMMAND kasm_numbers_test "${EXAMPLES_DIR}/numbers.asm")

add_executable(kasm_comments_test kasm_grammar_test.cpp)
target_link_libraries(kasm_comments_test kasmlang)
add_test(NAME kasm_comments_test COMMAND kasm_comments_test "${EXAMPLES_DIR}/comments.asm")

add_executable(kasm_integer_test kasm_integer_test.cpp)
target_link_libraries(kasm_integer_test utils)
add_test(NAME kasm_integer_test COMMAND kasm_integer_test)

add_executable(kasm_parser_test kasm_parser_test.cpp)
target_link_libraries(kasm_parser_test kasmlang)
add_test(NAME kasm_parser_test COMMAND kasm_parser_test)

add_executable(kasm_newline_test kasm_newline_test.cpp)
target_link_libraries(kasm_newline_test kasmlang)
add_test(NAME kasm_newline_test COMMAND kasm_newline_test)

add_executable(kasm_statements_test kasm_statements_test.cpp)
target_link_libraries(kasm_statements_test kasmlang)
add_test(NAME kasm_statements_test COMMAND kasm_statements_test "${EXAMPLES_DIR}/statements.asm")

add_executable(kasm_semantic_test kasm_semantic_test.cpp)
target_link_libraries(kasm_semantic_test kasmlang)
add_test(NAME kasm_semantic_test COMMAND kasm_semantic_test "${EXAMPLES_DIR}/directives.asm")

add_executable(kasm_bytes_test kasm_bytes_test.cpp)
target_link_libraries(kasm_bytes_test kasmlang)
add_test(NAME kasm_bytes_test COMMAND kasm_bytes_test)

add_executable(kasm_output_test kasm_output_test.cpp)
target_link_libraries(kasm_output_test kasmcore kasmlang)
add_test(NAME kasm_output_test COMMAND kasm_output_test)

add_test(NAME kasm_x86_encoding_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/x86_encoding/$<CONFIG>"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_x86_encoding_test.cmake")

add_executable(kasm_x86_decode_test kasm_x86_decode_test.cpp)
target_link_libraries(kasm_x86_decode_test PRIVATE kasmcore kasmlang)
add_dependencies(kasm_x86_decode_test x86_cpu)
add_test(NAME kasm_x86_decode_test COMMAND kasm_x86_decode_test
  "${EXAMPLES_DIR}/decode.asm" "$<TARGET_FILE:x86_cpu>"
  "${CMAKE_CURRENT_BINARY_DIR}/x86_decode_$<CONFIG>.bin")

add_test(NAME kasm_control_flow_test COMMAND kasm_x86_decode_test
  "${EXAMPLES_DIR}/control_flow.asm" "$<TARGET_FILE:x86_cpu>"
  "${CMAKE_CURRENT_BINARY_DIR}/control_flow_$<CONFIG>.bin" "control-flow")

foreach(bits IN ITEMS 16 32 64)
  add_test(NAME kasm_memory_${bits}_test COMMAND kasm_x86_decode_test
    "${EXAMPLES_DIR}/memory_${bits}.asm" "$<TARGET_FILE:x86_cpu>"
    "${CMAKE_CURRENT_BINARY_DIR}/memory_${bits}_$<CONFIG>.bin" "code${bits}")
endforeach()

foreach(bits IN ITEMS 16 32)
  add_test(NAME kasm_segment_registers_${bits}_test COMMAND kasm_x86_decode_test
    "${EXAMPLES_DIR}/segment_registers_${bits}.asm" "$<TARGET_FILE:x86_cpu>"
    "${CMAKE_CURRENT_BINARY_DIR}/segment_registers_${bits}_$<CONFIG>.bin" "segment${bits}")
endforeach()

add_test(NAME kasm_memory_errors_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/memory_errors/$<CONFIG>"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_memory_errors_test.cmake")

add_test(NAME kasm_include_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DSOURCE=${EXAMPLES_DIR}/include.asm"
  "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/include_$<CONFIG>.bin"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_include_test.cmake")

add_executable(kasm_include_filename_test kasm_include_filename_test.cpp)
target_link_libraries(kasm_include_filename_test PRIVATE kasmlang)
add_test(NAME kasm_include_filename_test COMMAND kasm_include_filename_test
  "${EXAMPLES_DIR}/include.asm" "${EXAMPLES_DIR}/lib/startup.inc")

add_test(NAME kasm_debug_map_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DEXAMPLES_DIR=${EXAMPLES_DIR}"
  "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/debug_map/$<CONFIG>"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_debug_map_test.cmake")

add_test(NAME kasm_output_paths_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/output_paths/$<CONFIG>"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_output_paths_test.cmake")

add_executable(kasm_x86_mode_test kasm_x86_mode_test.cpp)
target_include_directories(kasm_x86_mode_test PRIVATE "${CMAKE_SOURCE_DIR}/targets/cpus/x86")
target_link_libraries(kasm_x86_mode_test PRIVATE kasmlang)
add_test(NAME kasm_x86_mode_test COMMAND kasm_x86_mode_test
  "${EXAMPLES_DIR}/x86_modes.asm" "${EXAMPLES_DIR}/mov_imm64.asm")

add_executable(kasm_x86_control_moves_test kasm_x86_control_moves_test.cpp)
target_include_directories(kasm_x86_control_moves_test PRIVATE "${CMAKE_SOURCE_DIR}/targets/cpus/x86")
target_link_libraries(kasm_x86_control_moves_test PRIVATE kasmlang)
add_test(NAME kasm_x86_control_moves_test COMMAND kasm_x86_control_moves_test
  "${EXAMPLES_DIR}/control_registers.asm")

add_executable(kasm_x86_or_immediate_test kasm_x86_or_immediate_test.cpp)
target_include_directories(kasm_x86_or_immediate_test PRIVATE "${CMAKE_SOURCE_DIR}/targets/cpus/x86")
target_link_libraries(kasm_x86_or_immediate_test PRIVATE kasmlang)
add_test(NAME kasm_x86_or_immediate_test COMMAND kasm_x86_or_immediate_test
  "${EXAMPLES_DIR}/or_immediate.asm")

add_test(NAME kasm_code_modes_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DSOURCE=${EXAMPLES_DIR}/code_modes.asm"
  "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/code_modes_$<CONFIG>.bin"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_code_modes_test.cmake")

add_test(NAME kasm_code_modes_errors_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/code_modes_errors/$<CONFIG>"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_code_modes_errors_test.cmake")

add_test(NAME kasm_org_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DSOURCE=${EXAMPLES_DIR}/org.asm"
  "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/org/$<CONFIG>"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_org_test.cmake")

add_test(NAME kasm_absolute_fixups_test COMMAND ${CMAKE_COMMAND}
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DSOURCE=${EXAMPLES_DIR}/os32.asm"
  "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/absolute_fixups/$<CONFIG>"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/kasm_absolute_fixups_test.cmake")

find_program(QEMU_SYSTEM_I386 NAMES qemu-system-i386)
foreach(exception IN ITEMS invalid_opcode general_protection)
  set(exception_test
    "${CMAKE_COMMAND}"
    "-DKASM=$<TARGET_FILE:kasm>"
    "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
    "-DSOURCE=${EXAMPLES_DIR}/os32_${exception}.asm"
    "-DEXCEPTION=${exception}"
    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/os32_${exception}/$<CONFIG>")
  set(exception_script "${CMAKE_CURRENT_SOURCE_DIR}/kasm_os32_exception_test.cmake")
  add_test(NAME kasm_os32_${exception}_test
    COMMAND ${exception_test} -P "${exception_script}")
  if(QEMU_SYSTEM_I386)
    add_test(NAME kasm_os32_${exception}_qemu_test
      COMMAND ${exception_test} "-DQEMU=${QEMU_SYSTEM_I386}" -P "${exception_script}")
  endif()
endforeach()

find_program(QEMU_SYSTEM_X86_64 NAMES qemu-system-x86_64)
set(paging_boot64_test
  "${CMAKE_COMMAND}"
  "-DKASM=$<TARGET_FILE:kasm>"
  "-DX86_PLUGIN=$<TARGET_FILE:x86_cpu>"
  "-DEXAMPLES_DIR=${EXAMPLES_DIR}"
  "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/paging_boot64/$<CONFIG>")
set(paging_boot64_script "${CMAKE_CURRENT_SOURCE_DIR}/kasm_paging_boot64_test.cmake")
add_test(NAME kasm_paging_boot64_test
  COMMAND ${paging_boot64_test} -P "${paging_boot64_script}")
if(QEMU_SYSTEM_X86_64)
  add_test(NAME kasm_paging_boot64_qemu_test
    COMMAND ${paging_boot64_test} "-DQEMU=${QEMU_SYSTEM_X86_64}" -P "${paging_boot64_script}")
endif()
