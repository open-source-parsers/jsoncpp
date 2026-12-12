cmake_minimum_required(VERSION 3.15)
project(jsoncpp_package_consumer LANGUAGES CXX)
enable_testing()

find_package(JsonCpp CONFIG REQUIRED)

if(NOT TARGET JsonCpp::JsonCpp)
    message(FATAL_ERROR "The compatibility target is missing")
endif()

add_executable(consumer_default main.cpp)
target_link_libraries(consumer_default PRIVATE JsonCpp::JsonCpp)
add_test(NAME consumer_default COMMAND consumer_default)

foreach(kind IN ITEMS Shared Static)
    if(EXPECT_${kind} AND NOT TARGET JsonCpp::JsonCpp${kind})
        message(FATAL_ERROR "The ${kind} target is missing")
    elseif(NOT EXPECT_${kind} AND TARGET JsonCpp::JsonCpp${kind})
        message(FATAL_ERROR "The ${kind} target should be absent")
    endif()

    if(EXPECT_${kind})
        add_executable(consumer_${kind} main.cpp)
        target_link_libraries(consumer_${kind} PRIVATE JsonCpp::JsonCpp${kind})
        add_test(NAME consumer_${kind} COMMAND consumer_${kind})
    endif()
endforeach()
