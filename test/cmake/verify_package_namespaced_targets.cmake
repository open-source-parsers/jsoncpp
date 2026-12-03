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

# Multi-config generators (e.g. Visual Studio) need the configuration that ctest
# selected via -C, exposed here as CTEST_CONFIGURATION_TYPE.
set(_build_config "$ENV{CTEST_CONFIGURATION_TYPE}")

set(_install_args
    --install "${JSONCPP_BUILD_DIR}"
    --prefix "${PREFIX}")
if(_build_config)
    list(APPEND _install_args --config "${_build_config}")
endif()
execute_process(
    COMMAND "${CMAKE_COMMAND}" ${_install_args}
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
        "-DJSONCPP_STATIC_WINDOWS_RUNTIME=${JSONCPP_STATIC_WINDOWS_RUNTIME}"
    RESULT_VARIABLE _configure_result
    OUTPUT_VARIABLE _configure_output
    ERROR_VARIABLE _configure_error)
if(NOT _configure_result EQUAL 0)
    message(FATAL_ERROR "consumer configure failed:\n${_configure_error}${_configure_output}")
endif()

set(_build_args --build "${CONSUMER_BUILD}")
if(_build_config)
    list(APPEND _build_args --config "${_build_config}")
endif()
execute_process(
    COMMAND "${CMAKE_COMMAND}" ${_build_args}
    RESULT_VARIABLE _build_result
    OUTPUT_VARIABLE _build_output
    ERROR_VARIABLE _build_error)
if(NOT _build_result EQUAL 0)
    message(FATAL_ERROR "consumer build failed:\n${_build_error}${_build_output}")
endif()

# Multi-config generators place the executable in a per-config subdirectory.
set(_exe_search_paths "${CONSUMER_BUILD}")
if(_build_config)
    list(APPEND _exe_search_paths "${CONSUMER_BUILD}/${_build_config}")
endif()
find_program(_consumer_exe NAMES jsoncpp_package_consumer PATHS ${_exe_search_paths} NO_DEFAULT_PATH)
if(NOT _consumer_exe)
    message(FATAL_ERROR "consumer executable not found in ${CONSUMER_BUILD}")
endif()

# On Windows the shared library is installed under <prefix>/bin, which is not on
# PATH, so the consumer executable cannot load the DLL unless we add it.
if(WIN32 AND EXPECT_SHARED_LIBS)
    set(ENV{PATH} "${PREFIX}/bin;${ENV{PATH}}")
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
