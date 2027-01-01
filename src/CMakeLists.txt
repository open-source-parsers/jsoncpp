# Decide which JsonCpp library the executables in this project link against.
#
# Which library exists depends on the BUILD_SHARED_LIBS, BUILD_STATIC_LIBS and
# BUILD_OBJECT_LIBS options, so the decision is made once here and shared by
# every consumer. The consumers used to hard-code a target name, which linked
# against a library that was not built at all when the matching option was
# disabled. CMake then treated the name as a plain library name and put
# "-ljsoncpp_static" on the link line, which failed with
# "cannot find -ljsoncpp_static" instead of reporting the real problem.
if(BUILD_SHARED_LIBS)
    set(JSONCPP_LIBRARY_TARGET jsoncpp_lib)
    set(JSONCPP_LIBRARY_IS_OBJECT FALSE)
elseif(BUILD_STATIC_LIBS)
    set(JSONCPP_LIBRARY_TARGET jsoncpp_static)
    set(JSONCPP_LIBRARY_IS_OBJECT FALSE)
elseif(BUILD_OBJECT_LIBS)
    set(JSONCPP_LIBRARY_TARGET jsoncpp_object)
    set(JSONCPP_LIBRARY_IS_OBJECT TRUE)
else()
    message(FATAL_ERROR
        "At least one of BUILD_SHARED_LIBS, BUILD_STATIC_LIBS or "
        "BUILD_OBJECT_LIBS must be enabled, otherwise no JsonCpp library is "
        "built.")
endif()

add_subdirectory(lib_json)
if(JSONCPP_WITH_TESTS)
    add_subdirectory(jsontestrunner)
endif()
if(JSONCPP_WITH_TESTS OR JSONCPP_WITH_FUZZING)
    add_subdirectory(test_lib_json)
endif()
