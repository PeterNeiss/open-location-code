# The C++ library on libq (https://github.com/PeterNeiss/libq): GCC 16.
cmake_minimum_required(VERSION 3.30)
project(openlocationcode CXX)

include(FetchContent)
FetchContent_Declare(
    libq
    GIT_REPOSITORY https://github.com/PeterNeiss/libq.git
    GIT_TAG 1513688cd4bc4d7bb6728429c0be9448b6e73d08 # after 0.15.0
)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.17.0
    FIND_PACKAGE_ARGS NAMES GTest
)
FetchContent_MakeAvailable(libq googletest)

add_library(openlocationcode openlocationcode.cc codearea.cc)
target_include_directories(openlocationcode PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(openlocationcode PUBLIC libq::libq)

enable_testing()
add_executable(openlocationcode_test openlocationcode_test.cc location_test.cc)
target_link_libraries(openlocationcode_test openlocationcode GTest::gtest_main)
# (The tests read test_data/ from the repository's root.)
add_test(NAME openlocationcode_test COMMAND openlocationcode_test
         WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/..)
