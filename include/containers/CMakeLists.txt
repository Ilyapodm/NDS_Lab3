add_library(nds_lab3_containers INTERFACE
    dynamic_array.hpp
    dynamic_array.tpp
    sequence.hpp
    array_sequence.hpp
    binary_heap.hpp
    binary_heap.tpp
    priority_queue.hpp
    priority_queue.tpp
    queue.hpp
    queue.tpp
)

target_include_directories(nds_lab3_containers INTERFACE "${PROJECT_SOURCE_DIR}/include")
target_compile_features(nds_lab3_containers INTERFACE cxx_std_23)
