
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

find_package(SDL3 3.2 CONFIG QUIET)
if(NOT TARGET SDL3::SDL3)
    set(SDL_SHARED OFF)
    set(SDL_STATIC ON)
    set(SDL_TEST_LIBRARY OFF)
    set(SDL_AUDIO OFF)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # sdl treats optional x11 extensions as required when their options are enabled
        find_package(X11 QUIET)
        set(sdl_extensions XCURSOR XINPUT XFIXES XRANDR XSCRNSAVER XTEST)
        set(x11_components Xcursor Xi Xfixes Xrandr Xss Xtst)
        foreach(extension component IN ZIP_LISTS sdl_extensions x11_components)
            if(NOT X11_${component}_FOUND)
                set(SDL_X11_${extension} OFF)
            endif()
        endforeach()
        if(NOT X11_Xi_FOUND)
            set(SDL_X11_XFIXES OFF)
        endif()
    endif()
    FetchContent_Declare(sdl3
        URL https://libsdl.org/release/SDL3-3.4.22.tar.gz
        URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
    )
    FetchContent_MakeAvailable(sdl3)
endif()

FetchContent_Declare(imgui
    URL https://codeload.github.com/ocornut/imgui/tar.gz/refs/tags/v1.93.1
    URL_HASH SHA256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
)
FetchContent_MakeAvailable(imgui)

add_library(nds_lab3_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
)
target_include_directories(nds_lab3_imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR})
target_link_libraries(nds_lab3_imgui PUBLIC SDL3::SDL3)

add_executable(nds_lab3_gui WIN32 main.cpp graph_app.cpp graph_canvas.cpp network_app.cpp)
target_link_libraries(nds_lab3_gui PRIVATE nds_lab3_imgui nds_lab3_generators nds_lab3_network)
if(MSVC)
    target_compile_options(nds_lab3_gui PRIVATE /utf-8)
endif()
add_custom_command(TARGET nds_lab3_gui POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:nds_lab3_gui>/assets"
)
