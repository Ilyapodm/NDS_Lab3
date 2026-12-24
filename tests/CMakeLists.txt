find_package(GTest CONFIG QUIET)

if(NOT TARGET GTest::gtest_main)
    include(FetchContent)

    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()

    if(MSVC)
        set(gtest_force_shared_crt ON CACHE BOOL "Use the same runtime as the test executable")
    endif()

    FetchContent_Declare(googletest
        URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
        URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    )
    FetchContent_MakeAvailable(googletest)
endif()

include(GoogleTest)

add_executable(nds_lab3_heap_tests test_binary_heap.cpp)
target_link_libraries(nds_lab3_heap_tests PRIVATE nds_lab3_containers GTest::gtest_main)
gtest_discover_tests(nds_lab3_heap_tests)

add_executable(nds_lab3_sequence_tests test_array_sequence.cpp)
target_link_libraries(nds_lab3_sequence_tests PRIVATE nds_lab3_containers GTest::gtest_main)
gtest_discover_tests(nds_lab3_sequence_tests)

add_executable(nds_lab3_array_tests test_dynamic_array.cpp)
target_link_libraries(nds_lab3_array_tests PRIVATE nds_lab3_containers GTest::gtest_main)
gtest_discover_tests(nds_lab3_array_tests)

add_executable(nds_lab3_priority_queue_tests test_priority_queue.cpp)
target_link_libraries(nds_lab3_priority_queue_tests PRIVATE nds_lab3_containers GTest::gtest_main)
gtest_discover_tests(nds_lab3_priority_queue_tests)

add_executable(nds_lab3_graph_tests test_directed_graph.cpp)
target_link_libraries(nds_lab3_graph_tests PRIVATE nds_lab3_graph GTest::gtest_main)
gtest_discover_tests(nds_lab3_graph_tests)

add_executable(nds_lab3_search_tests test_shortest_path.cpp)
target_link_libraries(nds_lab3_search_tests PRIVATE nds_lab3_algorithms GTest::gtest_main)
gtest_discover_tests(nds_lab3_search_tests)

add_executable(nds_lab3_generator_tests test_graph_generator.cpp)
target_link_libraries(nds_lab3_generator_tests PRIVATE nds_lab3_generators GTest::gtest_main)
gtest_discover_tests(nds_lab3_generator_tests)

add_executable(nds_lab3_network_tests test_network.cpp)
target_link_libraries(nds_lab3_network_tests PRIVATE nds_lab3_network GTest::gtest_main)
gtest_discover_tests(nds_lab3_network_tests)
