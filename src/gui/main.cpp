#include "palette.hpp"
#include "graph_app.hpp"
#include "network_app.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_sdlrenderer3.h>
#include <imgui.h>

#include <cstdlib>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

void setup_style() {
    auto& style = ImGui::GetStyle();
    style.FontSizeBase = 16.0f;
    style.WindowPadding = {16.0f, 14.0f};
    style.FramePadding = {9.0f, 5.0f};
    style.CellPadding = {8.0f, 4.0f};
    style.ItemSpacing = {8.0f, 7.0f};
    style.WindowRounding = 10.0f;
    style.ChildRounding = 11.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;

    auto& colors = style.Colors;
    colors[ImGuiCol_Text] = palette::text;
    colors[ImGuiCol_TextDisabled] = palette::muted;
    colors[ImGuiCol_WindowBg] = palette::background;
    colors[ImGuiCol_ChildBg] = palette::panel;
    colors[ImGuiCol_PopupBg] = palette::panel;
    colors[ImGuiCol_TitleBg] = palette::input;
    colors[ImGuiCol_TitleBgActive] = palette::input;
    colors[ImGuiCol_ModalWindowDimBg] = {0.015f, 0.027f, 0.049f, 0.72f};
    colors[ImGuiCol_Border] = palette::border;
    colors[ImGuiCol_FrameBg] = palette::input;
    colors[ImGuiCol_FrameBgHovered] = palette::hover;
    colors[ImGuiCol_FrameBgActive] = palette::hover;
    colors[ImGuiCol_Button] = palette::input;
    colors[ImGuiCol_ButtonHovered] = palette::hover;
    colors[ImGuiCol_ButtonActive] = palette::border;
    colors[ImGuiCol_Header] = palette::input;
    colors[ImGuiCol_HeaderHovered] = palette::hover;
    colors[ImGuiCol_HeaderActive] = palette::border;
    colors[ImGuiCol_Tab] = palette::input;
    colors[ImGuiCol_TabHovered] = palette::hover;
    colors[ImGuiCol_TabSelected] = palette::hover;
    colors[ImGuiCol_TabSelectedOverline] = palette::accent;
    colors[ImGuiCol_TabDimmed] = palette::input;
    colors[ImGuiCol_TabDimmedSelected] = palette::hover;
    colors[ImGuiCol_TabDimmedSelectedOverline] = palette::accent;
    colors[ImGuiCol_CheckMark] = palette::accent;
    colors[ImGuiCol_NavCursor] = palette::accent;
    colors[ImGuiCol_Separator] = palette::border;
    colors[ImGuiCol_TableHeaderBg] = palette::input;
    colors[ImGuiCol_TableBorderStrong] = palette::border;
    colors[ImGuiCol_TableBorderLight] = {0.14f, 0.2f, 0.29f, 1.0f};
    colors[ImGuiCol_TableRowBgAlt] = {0.105f, 0.153f, 0.235f, 1.0f};
    colors[ImGuiCol_ScrollbarBg] = palette::panel;
    colors[ImGuiCol_ScrollbarGrab] = palette::border;
}

int run_window() {
    SDL_Window* window_handle = nullptr;
    SDL_Renderer* renderer_handle = nullptr;
    if (!SDL_CreateWindowAndRenderer("Графы · ЛР 3", 1280, 850,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY,
                                     &window_handle, &renderer_handle)) {
        throw std::runtime_error(SDL_GetError());
    }
    const std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(window_handle, SDL_DestroyWindow);
    const std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(renderer_handle, SDL_DestroyRenderer);
    SDL_SetWindowMinimumSize(window.get(), 1060, 720);
    const bool vsync = SDL_SetRenderVSync(renderer.get(), 1);

    IMGUI_CHECKVERSION();
    const auto destroy_context = [](ImGuiContext* ctx) { ImGui::DestroyContext(ctx); };
    const std::unique_ptr<ImGuiContext, decltype(destroy_context)> context(ImGui::CreateContext(), destroy_context);
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;
    setup_style();

    const char* base_path = SDL_GetBasePath();
    if (!base_path) {
        throw std::runtime_error(SDL_GetError());
    }
    const std::string assets = std::string(base_path) + "assets/";
    ImFontConfig font_config;
    font_config.Flags |= ImFontFlags_NoLoadError;
    io.FontDefault = io.Fonts->AddFontFromFileTTF((assets + "DejaVuSans.ttf").c_str(), 16.0f, &font_config);
    ImFont* heading_font = io.Fonts->AddFontFromFileTTF((assets + "DejaVuSans-Bold.ttf").c_str(), 28.0f, &font_config);
    if (!io.FontDefault || !heading_font) {
        throw std::runtime_error("Не удалось загрузить шрифты из " + assets);
    }

    GraphApp app;
    NetworkApp network_app;
    if (!ImGui_ImplSDL3_InitForSDLRenderer(window.get(), renderer.get())) {
        throw std::runtime_error("Не удалось подключить SDL к Dear ImGui");
    }
    if (!ImGui_ImplSDLRenderer3_Init(renderer.get())) {
        ImGui_ImplSDL3_Shutdown();
        throw std::runtime_error("Не удалось запустить отрисовку Dear ImGui");
    }

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT
                || (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED
                    && event.window.windowID == SDL_GetWindowID(window.get()))) {
                running = false;
            }
        }
        if (SDL_GetWindowFlags(window.get()) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(33);
            continue;
        }

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        ImGui::Begin("Graph Lab", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
        if (ImGui::BeginTabBar("application")) {
            if (ImGui::BeginTabItem("Редактор графов")) {
                app.draw(*heading_font);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Маршрутизация сети")) {
                network_app.draw(*heading_font);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::End();
        ImGui::Render();

        SDL_SetRenderScale(renderer.get(), io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColorFloat(renderer.get(), palette::background.x, palette::background.y,
                                    palette::background.z, 1.0f);
        SDL_RenderClear(renderer.get());
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer.get());
        SDL_RenderPresent(renderer.get());
        if (!vsync) {
            SDL_Delay(16);
        }
    }

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    return EXIT_SUCCESS;
}

} // namespace

int main(int, char**) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Ошибка запуска", SDL_GetError(), nullptr);
        return EXIT_FAILURE;
    }
    int result = EXIT_FAILURE;
    try {
        result = run_window();
    } catch (const std::exception& error) {
        SDL_Log("%s", error.what());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Ошибка запуска", error.what(), nullptr);
    }
    SDL_Quit();
    return result;
}
