# Keep the existing default target for compatibility, and expose each library
# explicitly so consumers can choose their linkage when both are installed.
if (TARGET jsoncpp_static AND NOT TARGET JsonCpp::JsonCppStatic)
    add_library(JsonCpp::JsonCppStatic INTERFACE IMPORTED)
    set_target_properties(JsonCpp::JsonCppStatic PROPERTIES INTERFACE_LINK_LIBRARIES "jsoncpp_static")
endif ()

if (TARGET jsoncpp_lib AND NOT TARGET JsonCpp::JsonCppShared)
    add_library(JsonCpp::JsonCppShared INTERFACE IMPORTED)
    set_target_properties(JsonCpp::JsonCppShared PROPERTIES INTERFACE_LINK_LIBRARIES "jsoncpp_lib")
endif ()

# An object library's object files are only propagated when the object target
# itself is linked, not when it is reached through INTERFACE_LINK_LIBRARIES.
# Alias the imported object target directly; aliasing a non-GLOBAL imported
# target needs CMake 3.18 or newer.
if (CMAKE_VERSION VERSION_GREATER_EQUAL 3.18.0)
    if (TARGET jsoncpp_object AND NOT TARGET JsonCpp::JsonCppObject)
        add_library(JsonCpp::JsonCppObject ALIAS jsoncpp_object)
    endif ()
endif ()

if (NOT TARGET JsonCpp::JsonCpp)
    if (TARGET jsoncpp_static)
        add_library(JsonCpp::JsonCpp INTERFACE IMPORTED)
        set_target_properties(JsonCpp::JsonCpp PROPERTIES INTERFACE_LINK_LIBRARIES "JsonCpp::JsonCppStatic")
    elseif (TARGET jsoncpp_lib)
        add_library(JsonCpp::JsonCpp INTERFACE IMPORTED)
        set_target_properties(JsonCpp::JsonCpp PROPERTIES INTERFACE_LINK_LIBRARIES "JsonCpp::JsonCppShared")
    elseif (CMAKE_VERSION VERSION_GREATER_EQUAL 3.18.0 AND TARGET jsoncpp_object)
        add_library(JsonCpp::JsonCpp ALIAS jsoncpp_object)
    endif ()
endif ()
