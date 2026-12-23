option(NDS_BUILD_GUI "Build the SDL3 and Dear ImGui graph editor" OFF)
if(NDS_BUILD_GUI)
    add_subdirectory(gui)
endif()
