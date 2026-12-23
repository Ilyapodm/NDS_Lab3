add_library(nds_lab3_dictionaries INTERFACE
    idict.hpp
    avl_dict.hpp
)

target_link_libraries(nds_lab3_dictionaries INTERFACE nds_lab3_tree)
