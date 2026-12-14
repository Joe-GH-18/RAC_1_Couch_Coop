# A mod for OpenRAC's native port, and the top of its repository (docs/port/MODS.md, section 10):
# copy this folder, rename the target and the id, write your code.
#
#   python3 tools/fetch_sdk.py                     # the SDK sdk.lock pins, into .sdk/
#   cmake -S . -B build -G Ninja
#   cmake --build build
#   python3 .sdk/openrac-mod-sdk-*/tools/package_mod.py build/package/rac1_splitscreen   # dist/rac1-splitscreen-0.1.0-<platform>.zip
#
# Push a tag v0.1.0 and the workflow (.github/workflows/build.yml) publishes the release the
# launcher installs from.
cmake_minimum_required(VERSION 3.20)
project(rac1_splitscreen LANGUAGES C CXX)

# The SDK: the release sdk.lock pins (tools/fetch_sdk.py puts it in .sdk/); OPENRAC_SDK=<dir> (an
# unpacked SDK, or sdk/ in a checkout of OpenRAC) or OpenRACMod_DIR=<dir>/cmake for another.
if(NOT OpenRACMod_DIR)
  if(DEFINED OPENRAC_SDK)
    set(OpenRACMod_DIR "${OPENRAC_SDK}/cmake")
  elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sdk.lock")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/sdk.lock" lock)
    string(JSON sdk_version GET "${lock}" version)
    set(OpenRACMod_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.sdk/openrac-mod-sdk-${sdk_version}/cmake")
    if(NOT EXISTS "${OpenRACMod_DIR}/OpenRACModConfig.cmake")
      message(FATAL_ERROR "No OpenRAC mod SDK ${sdk_version}: run python3 tools/fetch_sdk.py first "
                          "(or pass -DOPENRAC_SDK=<an unpacked SDK>)")
    endif()
  endif()
endif()
find_package(OpenRACMod 1.20 REQUIRED)

openrac_add_mod(rac1_splitscreen MANIFEST openrac-mod.json SOURCES src/mod.cpp)
# The mod's own models (tools/make_rope_glb.py), beside the manifest in the package.
get_target_property(rac1_splitscreen_package rac1_splitscreen OPENRAC_MOD_PACKAGE_DIR)
add_custom_command(TARGET rac1_splitscreen POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets" "${rac1_splitscreen_package}/assets"
  VERBATIM)

# Host tests of the pure logic (no game needed): ctest --test-dir build
enable_testing()
add_executable(rac1_splitscreen_logic_test tests/logic_test.cpp)
target_compile_features(rac1_splitscreen_logic_test PRIVATE cxx_std_17)
add_test(NAME rac1_splitscreen_logic COMMAND rac1_splitscreen_logic_test)
