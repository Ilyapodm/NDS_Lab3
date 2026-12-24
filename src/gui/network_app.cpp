#include "network_app.hpp"
#include "palette.hpp"

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
using network::devices;
constexpr ImU32 mint = IM_COL32(108,230,207,255);
constexpr ImU32 red = IM_COL32(255,144,146,255);
constexpr ImU32 grey = IM_COL32(116,145,178,255);
constexpr ImU32 dark = IM_COL32(14,22,37,255);
constexpr ImU32 white = IM_COL32(237,245,255,255);
constexpr ImU32 gold = IM_COL32(255,200,80,255);

ImVec2 between(ImVec2 a, ImVec2 b, float t) {
    return {std::lerp(a.x,b.x,t), std::lerp(a.y,b.y,t)};
}

float distance(ImVec2 a, ImVec2 b) {
    return std::hypot(a.x-b.x, a.y-b.y);
}

void centered(ImDrawList& draw, ImVec2 p, ImU32 color, const char* text) {
    const auto size = ImGui::CalcTextSize(text);
    draw.AddText({p.x-size.x/2, p.y-size.y/2}, color, text);
}

void device_icon(ImDrawList& draw, ImVec2 p, const network::Device& device, bool endpoint) {
    using enum network::Kind;
    const auto [x,y] = p;
    const auto color = device.kind == Router ? mint : device.kind == Computer ?
        IM_COL32(124,182,255,255) : IM_COL32(195,163,255,255);
    if (endpoint) draw.AddCircle(p, 37, gold, 48, 2);
    if (device.kind == Router) {
        draw.AddCircleFilled(p, 27, dark);
        draw.AddCircle(p, 27, color, 40, 2);
    } else {
        draw.AddRectFilled({x-27,y-20}, {x+27,y+20}, dark, 5);
        draw.AddRect({x-27,y-20}, {x+27,y+20}, color, 5.f, 2.f);
        if (device.kind == Computer) {
            draw.AddLine({x,y+20},{x,y+26},color,2);
            draw.AddLine({x-12,y+26},{x+12,y+26},color,2);
        } else {
            for (float dy : {-13.f,13.f}) draw.AddLine({x-19,y+dy},{x+19,y+dy},color,2);
        }
    }
    centered(draw,p,color,device.name);
}
} // namespace

void NetworkApp::recalculate() {
    elapsed_ms.reset();
    route = net.route(source, target);
}

void NetworkApp::endpoint(const char* label, std::size_t& index) {
    ImGui::TextDisabled("%s", label);
    const auto caption = [](std::size_t i) {
        return devices[i].name + std::string("    ") + network::ip(i);
    };
    ImGui::SetNextItemWidth(-1);
    ImGui::PushID(label);
    if (ImGui::BeginCombo("##device", caption(index).c_str())) {
        for (std::size_t i = 0; i < devices.size(); ++i) {
            if (ImGui::Selectable(caption(i).c_str(), index == i)) {
                index = i;
                recalculate();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::PopID();
}

void NetworkApp::draw(ImFont& heading) {
    ImGui::BeginChild("routing", {306,0}, ImGuiChildFlags_Borders);
    ImGui::PushFont(&heading, 22);
    ImGui::TextUnformatted("Доставка пакета");
    ImGui::PopFont();
    endpoint("Отправитель", source);
    endpoint("Получатель", target);
    if (ImGui::Button("Найти маршрут", {-1,0})) recalculate();
    ImGui::BeginDisabled(!route || (elapsed_ms && *elapsed_ms < route->duration()));
    ImGui::PushStyleColor(ImGuiCol_Button, palette::accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, palette::accent_hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, palette::accent_hover);
    ImGui::PushStyleColor(ImGuiCol_Text, palette::background);
    if (ImGui::Button("Отправить пакет", {-1,34})) elapsed_ms = 0;
    ImGui::PopStyleColor(4);
    ImGui::EndDisabled();
    if (ImGui::Button("Сбросить сеть", {-1,0})) {
        net = {};
        source = 0;
        target = 4;
        recalculate();
    }
    ImGui::Separator();
    if (!route) {
        ImGui::TextColored(palette::error, "Узел недоступен");
        ImGui::TextWrapped("Включите отключённые каналы, чтобы восстановить связь.");
    } else {
        const float total = route->duration();
        if (elapsed_ms) {
            // Keep relative hop times while limiting playback to five seconds.
            *elapsed_ms = std::min(total, *elapsed_ms + ImGui::GetIO().DeltaTime * std::max(6.f, total / 5.f));
        }
        const char* status = !elapsed_ms ? "Маршрут найден" :
            *elapsed_ms < total ? "Пакет в пути" : "Пакет доставлен";
        ImGui::TextColored(palette::accent, "%s", status);
        ImGui::Text("Задержка   %d мс    ·    Переходов   %zu", route->duration(), route->size-1);
        if (elapsed_ms) ImGui::ProgressBar(total ? *elapsed_ms/total : 1.f, {-1, 8}, "");
        ImGui::Spacing();
        ImGui::TextDisabled("Узел");
        ImGui::SameLine(143);
        ImGui::TextDisabled("Время от старта");
        for (std::size_t i = 0; i < route->size; ++i) {
            const auto hop = route->hops[i];
            const bool passed = elapsed_ms && *elapsed_ms >= hop.arrival_ms;
            ImGui::TextColored(passed ? palette::accent : palette::text, "%zu.  %s",
                               i+1, devices[hop.device].name);
            ImGui::SameLine(207);
            ImGui::Text("%d мс", hop.arrival_ms);
        }
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("network-map", {0,0}, ImGuiChildFlags_Borders);
    ImGui::PushFont(&heading, 21);
    ImGui::TextUnformatted("Схема сети");
    ImGui::PopFont();
    ImGui::SameLine();
    const auto active = std::ranges::count(net.links(), true, &network::Link::enabled);
    ImGui::TextDisabled("   Каналы   %d / %zu     ·     Дейкстра", int(active), net.links().size());
    ImGui::TextColored(palette::accent,"━ Маршрут");
    ImGui::SameLine(); ImGui::TextDisabled("    ━ Канал");
    ImGui::SameLine(); ImGui::TextColored(palette::error,"    ┄ Обрыв");
    ImGui::SameLine(); ImGui::TextDisabled("    Задержки в мс");
    diagram();
    ImGui::TextDisabled("ЛКМ по каналу — отключить или вернуть    ·    ПКМ — изменить задержку");
    ImGui::EndChild();
}

void NetworkApp::diagram() {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    auto size = ImGui::GetContentRegionAvail();
    size.y = std::max(180.f, size.y - ImGui::GetTextLineHeightWithSpacing());
    ImGui::InvisibleButton("##diagram", size);
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 mouse = ImGui::GetMousePos();
    auto& draw = *ImGui::GetWindowDrawList();
    draw.AddRectFilled(origin, {origin.x+size.x,origin.y+size.y}, dark, 9);
    const auto position = [&](std::size_t i) {
        const auto& d = devices[i];
        return ImVec2{origin.x+48+d.x*(size.x-96), origin.y+36+d.y*(size.y-72)};
    };

    // Pick the nearest segment, leaving the device icons available for IP tooltips.
    const auto& links = net.links();
    std::optional<std::size_t> selected;
    float nearest = 12;
    for (std::size_t i = 0; hovered && i < links.size(); ++i) {
        const auto a = position(links[i].a), b = position(links[i].b);
        if (distance(mouse,a) < 37 || distance(mouse,b) < 37) continue;
        const float x = b.x-a.x, y = b.y-a.y;
        const float t = ((mouse.x-a.x)*x+(mouse.y-a.y)*y)/(x*x+y*y);
        const float gap = distance(mouse, between(a,b,std::clamp(t,0.f,1.f)));
        const auto mid = between(a,b,.5f);
        const bool label = std::abs(mouse.x-mid.x)<21 && std::abs(mouse.y-mid.y)<13;
        if (gap < nearest || label) {
            nearest = label ? 0 : gap;
            selected = i;
        }
    }
    if (selected) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            net.toggle(*selected);
            recalculate();
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            editing = *selected;
            ImGui::OpenPopup("link");
        }
    }
    if (ImGui::BeginPopup("link")) {
        const auto& link = links[editing];
        ImGui::Text("%s ↔ %s", devices[link.a].name, devices[link.b].name);
        int ms = link.delay;
        ImGui::SetNextItemWidth(200);
        if (ImGui::SliderInt("##ms",&ms,1,100,"%d мс",ImGuiSliderFlags_AlwaysClamp)) {
            net.set_delay(editing,ms);
            recalculate();
        }
        if (ImGui::MenuItem(link.enabled ? "Отключить канал" : "Включить канал")) {
            net.toggle(editing);
            recalculate();
        }
        ImGui::EndPopup();
    }

    for (std::size_t i = 0; i < links.size(); ++i) {
        const auto& link = links[i];
        const auto a = position(link.a), b = position(link.b);
        bool on_path = false;
        for (std::size_t j = 1; route && j < route->size; ++j) {
            if (link.connects(route->hops[j-1].device, route->hops[j].device)) {
                on_path = true;
                break;
            }
        }
        const ImU32 color = selected == i ? white : !link.enabled ? red : on_path ? mint : grey;
        if (link.enabled) {
            draw.AddLine(a,b,color,on_path ? 4 : 2);
        } else {
            const float step = 14 / distance(a,b);
            for (float t = 0; t < 1; t += step)
                draw.AddLine(between(a,b,t),between(a,b,std::min(1.f,t+step*.55f)),color,2);
        }
        const auto [x,y] = between(a,b,.5f);
        char text[16];
        std::snprintf(text,sizeof text,"%d",link.delay);
        draw.AddRectFilled({x-21,y-13},{x+21,y+13},dark,7);
        draw.AddRect({x-21,y-13},{x+21,y+13},color,7.f);
        centered(draw,{x,y},color,text);
    }

    for (std::size_t i = 0; i < devices.size(); ++i) {
        const auto p = position(i);
        device_icon(draw,p,devices[i],i == source || i == target);
        if (hovered && distance(mouse,p)<35)
            ImGui::SetTooltip("%s  ·  %s",devices[i].name,network::ip(i).c_str());
    }
    if (route && elapsed_ms) {
        ImVec2 packet = position(target);
        for (std::size_t i = 1; i < route->size; ++i) {
            const auto a = route->hops[i-1], b = route->hops[i];
            if (*elapsed_ms >= b.arrival_ms) continue;
            const float t = (*elapsed_ms-a.arrival_ms)/(b.arrival_ms-a.arrival_ms);
            packet = between(position(a.device),position(b.device),t);
            break;
        }
        if (*elapsed_ms >= route->duration()) packet.y -= 36;
        draw.AddCircleFilled(packet,11,IM_COL32(255,200,80,80));
        draw.AddCircleFilled(packet,7,gold);
        draw.AddCircleFilled(packet,3,white);
    }
}
