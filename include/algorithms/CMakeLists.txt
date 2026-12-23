add_library(nds_lab3_algorithms INTERFACE
    shortest_path.hpp
    shortest_path.tpp
)

target_link_libraries(nds_lab3_algorithms INTERFACE nds_lab3_graph nds_lab3_containers)
