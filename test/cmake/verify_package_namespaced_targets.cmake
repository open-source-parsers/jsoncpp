cmake_minimum_required(VERSION 3.10)

foreach(_required_var JSONCPP_BUILD_DIR JSONCPP_SOURCE_DIR)
    if(NOT DEFINED ${_required_var})
        message(FATAL_ERROR "verify_package_namespaced_targets.cmake requires -D${_required_var}")
    endif()
endforeach()

set(PREFIX "${JSONCPP_BUILD_DIR}/package-test-prefix")
set(CONSUMER_SOURCE "${JSONCPP_BUILD_DIR}/package-test-consumer")
set(CONSUMER_BUILD "${JSONCPP_BUILD_DIR}/package-test-consumer-build")

file(REMOVE_RECURSE "${PREFIX}" "${CONSUMER_SOURCE}" "${CONSUMER_BUILD}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${JSONCPP_BUILD_DIR}" --prefix "${PREFIX}"
    RESULT_VARIABLE _install_result
    OUTPUT_VARIABLE _install_output
    ERROR_VARIABLE _install_error)
if(NOT _install_result EQUAL 0)
    message(FATAL_ERROR "cmake --install failed:\n${_install_error}${_install_output}")
endif()

set(_consumer_cmake "${JSONCPP_SOURCE_DIR}/test/cmake/consumer/CMakeLists.txt")
set(_consumer_main "${JSONCPP_SOURCE_DIR}/test/cmake/consumer/main.cpp")
file(COPY "${_consumer_cmake}" DESTINATION "${CONSUMER_SOURCE}")
file(COPY "${_consumer_main}" DESTINATION "${CONSUMER_SOURCE}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${CONSUMER_SOURCE}" -B "${CONSUMER_BUILD}"
        "-DCMAKE_PREFIX_PATH=${PREFIX}"
        "-DEXPECT_SHARED_LIBS=${EXPECT_SHARED_LIBS}"
        "-DEXPECT_STATIC_LIBS=${EXPECT_STATIC_LIBS}"
    RESULT_VARIABLE _configure_result
    OUTPUT_VARIABLE _configure_output
    ERROR_VARIABLE _configure_error)
if(NOT _configure_result EQUAL 0)
    message(FATAL_ERROR "consumer configure failed:\n${_configure_error}${_configure_output}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${CONSUMER_BUILD}"
    RESULT_VARIABLE _build_result
    OUTPUT_VARIABLE _build_output
    ERROR_VARIABLE _build_error)
if(NOT _build_result EQUAL 0)
    message(FATAL_ERROR "consumer build failed:\n${_build_error}${_build_output}")
endif()

find_program(_consumer_exe NAMES jsoncpp_package_consumer PATHS "${CONSUMER_BUILD}" NO_DEFAULT_PATH)
if(NOT _consumer_exe)
    message(FATAL_ERROR "consumer executable not found in ${CONSUMER_BUILD}")
endif()

execute_process(
    COMMAND "${_consumer_exe}"
    RESULT_VARIABLE _run_result
    OUTPUT_VARIABLE _run_output
    ERROR_VARIABLE _run_error)
if(NOT _run_result EQUAL 0)
    message(FATAL_ERROR "consumer run failed:\n${_run_error}${_run_output}")
endif()

message(STATUS "namespaced target verification output: ${_run_output}")
