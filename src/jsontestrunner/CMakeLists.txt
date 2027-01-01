if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.12.0)
    # The new Python3 module is much more robust than the previous PythonInterp
    find_package(Python3 COMPONENTS Interpreter)
    # Set variables for backwards compatibility with cmake < 3.12.0
    set(PYTHONINTERP_FOUND ${Python3_Interpreter_FOUND})
    set(PYTHON_EXECUTABLE ${Python3_EXECUTABLE})
else()
    set(Python_ADDITIONAL_VERSIONS 3.8)
    find_package(PythonInterp 3)
endif()

add_executable(jsontestrunner_exe
    main.cpp
)

if(BUILD_SHARED_LIBS)
    if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.12.0)
        add_compile_definitions( JSON_DLL )
    else()
        add_definitions(-DJSON_DLL)
    endif()
endif()

if(JSONCPP_LIBRARY_IS_OBJECT)
    # Linking to an object target directly requires CMake 3.12.
    if(CMAKE_VERSION VERSION_LESS 3.12.0)
        message(FATAL_ERROR
            "Building JsonCpp as an object library requires CMake 3.12 or newer")
    endif()
    target_sources(jsontestrunner_exe PRIVATE $<TARGET_OBJECTS:${JSONCPP_LIBRARY_TARGET}>)
    target_compile_features(jsontestrunner_exe PRIVATE cxx_std_11)
else()
    target_link_libraries(jsontestrunner_exe ${JSONCPP_LIBRARY_TARGET})
endif()

set_target_properties(jsontestrunner_exe PROPERTIES OUTPUT_NAME jsontestrunner_exe)

if(UNIX)
    # Non-seekable input must be rejected cleanly, without an invalid allocation.
    # Check the message and exit status inside the shell; PASS_REGULAR_EXPRESSION
    # would make CTest ignore the exit status whenever the output matches.
    add_test(NAME jsontestrunner_non_seekable_input
        COMMAND /bin/sh -c
        "output=$(printf '%s' '{ \"value\": 42 }' | '$<TARGET_FILE:jsontestrunner_exe>' --parse-only /dev/stdin 2>&1); status=\$?; printf '%s\n' \"\$output\"; [ \"\$status\" -eq 3 ] && case \"\$output\" in *'Invalid input file: /dev/stdin'*) exit 0 ;; esac; exit 1")
endif()

if(PYTHONINTERP_FOUND)
    # Run end to end parser/writer tests
    set(TEST_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../test)
    set(RUNJSONTESTS_PATH ${TEST_DIR}/runjsontests.py)
    set(TEST_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/test-output")

    # Run unit tests in post-build
    # (default cmake workflow hides away the test result into a file, resulting in poor dev workflow?!?)
    add_custom_target(jsoncpp_readerwriter_tests
        "${PYTHON_EXECUTABLE}" -B "${RUNJSONTESTS_PATH}" --output-dir "${TEST_OUTPUT_DIR}/jsoncpp_check" $<TARGET_FILE:jsontestrunner_exe> "${TEST_DIR}/data"
        DEPENDS jsontestrunner_exe jsoncpp_test
    )
    add_custom_target(jsoncpp_check DEPENDS jsoncpp_readerwriter_tests)

    ## Create tests for dashboard submission, allows easy review of CI results https://my.cdash.org/index.php?project=jsoncpp
    add_test(NAME jsoncpp_readerwriter
        COMMAND "${PYTHON_EXECUTABLE}" -B "${RUNJSONTESTS_PATH}" --output-dir "${TEST_OUTPUT_DIR}/ctest" $<TARGET_FILE:jsontestrunner_exe> "${TEST_DIR}/data"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )
    add_test(NAME jsoncpp_readerwriter_json_checker
        COMMAND "${PYTHON_EXECUTABLE}" -B "${RUNJSONTESTS_PATH}" --with-json-checker --output-dir "${TEST_OUTPUT_DIR}/ctest" $<TARGET_FILE:jsontestrunner_exe> "${TEST_DIR}/data"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )

    add_test(NAME jsoncpp_runner_arguments
        COMMAND "${PYTHON_EXECUTABLE}" -B "${TEST_DIR}/test_runjsontests.py"
    )

    # Both tests share output files, need to prevent collision when running tests via ctest -j
    set_tests_properties(jsoncpp_readerwriter jsoncpp_readerwriter_json_checker
        PROPERTIES RESOURCE_LOCK "test_data_files"
    )
endif()
