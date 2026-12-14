cmake_minimum_required(VERSION 3.20)
project(split_pad_test LANGUAGES CXX)
find_package(OpenRACMod 1.41 REQUIRED PATHS "${OPENRAC_SDK}/cmake" NO_DEFAULT_PATH)
openrac_add_mod(split_pad_test MANIFEST fixture.json SOURCES pad.cpp)
