cmake_minimum_required(VERSION 3.10)

# Match the MSVC runtime library used to build jsoncpp when it was compiled with
# JSONCPP_STATIC_WINDOWS_RUNTIME, otherwise linking fails with LNK2038.
if(JSONCPP_STATIC_WINDOWS_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

project(jsoncpp_package_consumer CXX)

find_package(jsoncpp REQUIRED)

set(_expected_targets JsonCpp::JsonCpp JsonCpp::jsoncpp)
if(EXPECT_SHARED_LIBS)
    list(APPEND _expected_targets JsonCpp::JsonCppShared)
endif()
if(EXPECT_STATIC_LIBS)
    list(APPEND _expected_targets JsonCpp::JsonCppStatic)
endif()

foreach(_target IN LISTS _expected_targets)
    if(NOT TARGET ${_target})
        message(FATAL_ERROR "find_package(jsoncpp) did not provide ${_target}")
    endif()
endforeach()

if(EXPECT_SHARED_LIBS)
    get_target_property(_shared_link JsonCpp::JsonCppShared INTERFACE_LINK_LIBRARIES)
    if(NOT _shared_link STREQUAL "jsoncpp_lib")
        message(FATAL_ERROR "JsonCpp::JsonCppShared links '${_shared_link}', expected 'jsoncpp_lib'")
    endif()
    set(_expected_default JsonCpp::JsonCppShared)
else()
    set(_expected_default JsonCpp::JsonCppStatic)
endif()

get_target_property(_default_link JsonCpp::JsonCpp INTERFACE_LINK_LIBRARIES)
if(NOT _default_link STREQUAL "${_expected_default}")
    message(FATAL_ERROR "JsonCpp::JsonCpp links '${_default_link}', expected '${_expected_default}'")
endif()

get_target_property(_lowercase_link JsonCpp::jsoncpp INTERFACE_LINK_LIBRARIES)
if(NOT _lowercase_link STREQUAL "JsonCpp::JsonCpp")
    message(FATAL_ERROR "JsonCpp::jsoncpp links '${_lowercase_link}', expected 'JsonCpp::JsonCpp'")
endif()

if(EXPECT_STATIC_LIBS)
    get_target_property(_static_link JsonCpp::JsonCppStatic INTERFACE_LINK_LIBRARIES)
    if(NOT _static_link STREQUAL "jsoncpp_static")
        message(FATAL_ERROR "JsonCpp::JsonCppStatic links '${_static_link}', expected 'jsoncpp_static'")
    endif()
endif()

add_executable(jsoncpp_package_consumer main.cpp)
target_link_libraries(jsoncpp_package_consumer PRIVATE JsonCpp::JsonCpp)
