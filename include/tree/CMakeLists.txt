add_library(nds_lab3_tree INTERFACE
    avl_tree.hpp
    avl_tree.tpp
    node.hpp
    traversal_order.hpp
)

target_include_directories(nds_lab3_tree INTERFACE "${PROJECT_SOURCE_DIR}/include")
target_compile_features(nds_lab3_tree INTERFACE cxx_std_23)
target_link_libraries(nds_lab3_tree INTERFACE nds_lab3_containers)
