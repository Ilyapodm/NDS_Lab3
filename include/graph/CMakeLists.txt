add_library(nds_lab3_graph INTERFACE
    directed_graph.hpp
    directed_graph.tpp
)

target_include_directories(nds_lab3_graph INTERFACE "${PROJECT_SOURCE_DIR}/include")
target_compile_features(nds_lab3_graph INTERFACE cxx_std_23)
target_link_libraries(nds_lab3_graph INTERFACE nds_lab3_containers nds_lab3_tree nds_lab3_dictionaries)
