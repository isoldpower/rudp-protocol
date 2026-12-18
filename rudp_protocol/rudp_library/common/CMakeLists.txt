add_library(rudp_common INTERFACE)

if (BUILD_TESTING)
    add_executable(rudp_common_tests
        tests/rudp/common/endpoint_test.cpp
        tests/rudp/common/envelope_test.cpp
        tests/rudp/common/time_test.cpp)

    target_link_libraries(rudp_common_tests PRIVATE
        GTest::gtest_main
        GTest::gmock
        rudp_io
        cxx_setup)

    include(GoogleTest)
    gtest_discover_tests(rudp_common_tests)

endif()

target_include_directories(rudp_common INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
