add_library(nds_lab3_network STATIC network.cpp)
target_link_libraries(nds_lab3_network PUBLIC nds_lab3_algorithms)

option(NDS_BUILD_GUI "Build the SDL3 and Dear ImGui graph editor" OFF)
if(NDS_BUILD_GUI)
    add_subdirectory(gui)
endif()
