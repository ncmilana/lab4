add_executable(
    hamarc
    main.cpp
)

target_compile_features(hamarc PRIVATE cxx_std_23)
target_link_libraries(hamarc PRIVATE hamarc_lib)