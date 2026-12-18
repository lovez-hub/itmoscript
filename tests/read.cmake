execute_process(
    COMMAND "${RUNNER}" "${CMAKE_CURRENT_LIST_DIR}/read.is"
    INPUT_FILE "${CMAKE_CURRENT_LIST_DIR}/input.txt"
    OUTPUT_VARIABLE result
    COMMAND_ERROR_IS_FATAL ANY
    TIMEOUT 5
)
if(NOT result STREQUAL "input:42")
    message(FATAL_ERROR "Unexpected script output: ${result}")
endif()
