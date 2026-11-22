add_library(
    hamarc_lib
    parser.cpp
    core_logic.cpp
    hamming.cpp
    storage.cpp
)

target_compile_features(hamarc_lib PRIVATE cxx_std_23)
target_include_directories(hamarc_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})