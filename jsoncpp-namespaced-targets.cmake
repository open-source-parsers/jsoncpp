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

if (NOT TARGET JsonCpp::JsonCpp)
    if (TARGET jsoncpp_static)
        add_library(JsonCpp::JsonCpp INTERFACE IMPORTED)
        set_target_properties(JsonCpp::JsonCpp PROPERTIES INTERFACE_LINK_LIBRARIES "JsonCpp::JsonCppStatic")
    elseif (TARGET jsoncpp_lib)
        add_library(JsonCpp::JsonCpp INTERFACE IMPORTED)
        set_target_properties(JsonCpp::JsonCpp PROPERTIES INTERFACE_LINK_LIBRARIES "JsonCpp::JsonCppShared")
    endif ()
endif ()

if (TARGET jsoncpp_module AND NOT TARGET jsoncpp::module)
    add_library(jsoncpp::module ALIAS jsoncpp_module)
endif ()
