add_library(nds_lab3_graph INTERFACE)

target_include_directories(nds_lab3_graph INTERFACE "${PROJECT_SOURCE_DIR}/include")
target_compile_features(nds_lab3_graph INTERFACE cxx_std_23)
