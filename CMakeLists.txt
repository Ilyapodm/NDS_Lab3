cmake_minimum_required(VERSION 3.21)

project(nds_lab3 LANGUAGES CXX)

add_subdirectory(include)

if(PROJECT_IS_TOP_LEVEL)
    add_subdirectory(src)
    add_subdirectory(benchmarks)

    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
