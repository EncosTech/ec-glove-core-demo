cmake_minimum_required(VERSION 3.16)
project(ec_glove_core_demo LANGUAGES CXX)

find_package(ec_glove_core 2.4.0 CONFIG REQUIRED)

add_executable(demo main.cpp)
target_compile_features(demo PRIVATE cxx_std_17)
target_link_libraries(demo PRIVATE ec_glove_core::ec_glove_core)
