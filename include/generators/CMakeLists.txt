add_library(nds_lab3_generators STATIC
    graph_generator.hpp
    "${PROJECT_SOURCE_DIR}/src/graph_generator.cpp"
)

target_link_libraries(nds_lab3_generators PUBLIC nds_lab3_graph)
