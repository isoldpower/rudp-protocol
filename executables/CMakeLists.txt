add_executable(test_linkage main.cpp)
target_link_libraries(test_linkage
    PRIVATE rudp_common
    PRIVATE cxx_setup)

