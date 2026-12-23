#include "graph_app.hpp"
#include "palette.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>


namespace {

constexpr ImU32 start_color = IM_COL32(108, 230, 207, 255);
constexpr ImU32 goal_color = IM_COL32(255, 145, 150, 255);
constexpr ImU32 route_color = IM_COL32(255, 197, 79, 255);
constexpr ImU32 visited_color = IM_COL32(89, 164, 250, 255);
constexpr ImU32 ink = IM_COL32(14, 22, 37, 255);

}  // namespace

void GraphApp::changed(bool fit) {
    reset_search();
    message.clear();
    if (fit) { zoom = 1; pan = {}; }
    Point lo{1e10, 1e10}, hi{-1e10, -1e10};
    graph.for_each_vertex([&](ID, const Point& p) {
        lo.x = std::min(lo.x, p.x); lo.y = std::min(lo.y, p.y);
        hi.x = std::max(hi.x, p.x); hi.y = std::max(hi.y, p.y);
    });
    center = {(lo.x + hi.x) / 2, (lo.y + hi.y) / 2};
    span_x = std::max(0.0, hi.x - lo.x);
    span_y = std::max(0.0, hi.y - lo.y);

    // a manual edit can make straight-line distance overestimate the remaining cost
    geometric = true;
    roads.clear();
    graph.for_each_arc([&](ID from, ID to, double cost) {
        const Point a = graph.get_vertex_value(from)->get();
        const Point b = graph.get_vertex_value(to)->get();
        if (cost < generators::distance(a, b)) geometric = false;
        if (graph.arc_count() > 30000 || graph.vertex_count() > 10000) return;
        const auto reverse = graph.get_arc_weight(to, from);
        const bool equal = reverse && reverse->get() == cost;
        if (equal && from > to) return;
        roads.push_back(Road{a, b, cost, equal, reverse && !equal, from == to});
    });
}

void GraphApp::draw_canvas() {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 size{ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - 39};
    const ImVec2 end{origin.x + size.x, origin.y + size.y};
    const ImVec2 middle{origin.x + size.x / 2, origin.y + size.y / 2};
    ImGui::InvisibleButton("canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const auto& io = ImGui::GetIO();
    const bool hover = ImGui::IsItemHovered();
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
        pan.x += io.MouseDelta.x;
        pan.y += io.MouseDelta.y;
    }
    if (hover && io.MouseWheel != 0) {
        // keep the world point under the cursor fixed while zooming
        const float old = zoom;
        zoom = std::clamp(zoom * std::pow(1.2f, io.MouseWheel), 0.1f, 100.f);
        pan.x += (io.MousePos.x - middle.x - pan.x) * (1 - zoom / old);
        pan.y += (io.MousePos.y - middle.y - pan.y) * (1 - zoom / old);
    }

    // use one scale for both axes so a circle stays round and a grid stays square
    auto fit_scale = [&] {
        return std::min((size.x - 88) / std::max(1.0, span_x),
                        (size.y - 88) / std::max(1.0, span_y));
    };
    const double scale = zoom * fit_scale();
    auto screen = [&](const Point& p) -> ImVec2 {
        return {middle.x + pan.x + float((p.x - center.x) * scale),
                middle.y + pan.y + float((p.y - center.y) * scale)};
    };
    auto* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(origin, end, true);
    draw->AddRectFilled(origin, end, ink, 8);
    const ID n = graph.vertex_count();
    const bool simple = n > 10000 || graph.arc_count() > 30000;
    const float radius = std::clamp(135.f / std::sqrt(float(n + 1)) * std::sqrt(zoom), 2.f, 17.f);
    const bool detail = !simple && roads.size() < 1500 && radius >= 7;

    // equal reverse arcs share a segment. unequal ones run on separate parallel lanes.
    for (ID i = 0; i < roads.size(); ++i) {
        const auto& road = roads[i];
        ImVec2 a = screen(road.a), b = screen(road.b);
        const auto line = IM_COL32(76, 105, 139, 220);
        const float length = std::hypot(b.x - a.x, b.y - a.y);
        ImVec2 label{a.x, a.y - radius - 23};
        if (road.loop) {
            draw->AddCircle({a.x, a.y - radius - 8}, 11, line, 20, 2);
        } else if (length > 0) {
            const float dx = (b.x - a.x) / length, dy = (b.y - a.y) / length;
            const float shift = road.offset ? 5 : 0;
            a.x -= shift * dy; a.y += shift * dx;
            b.x -= shift * dy; b.y += shift * dx;
            draw->AddLine(a, b, line, detail ? 1.7f : 1.f);
            auto arrow = [&](ImVec2 p, float x, float y) {
                p.x -= x * (radius + 1); p.y -= y * (radius + 1);
                draw->AddTriangleFilled(p, {p.x - 7*x - 4*y, p.y - 7*y + 4*x},
                                           {p.x - 7*x + 4*y, p.y - 7*y - 4*x}, IM_COL32(143,169,198,255));
            };
            if (arrows && detail && length > 2 * radius + 17) {
                arrow(b, dx, dy);
                if (road.symmetric) arrow(a, -dx, -dy);
            }
            label = {(a.x + b.x) / 2 - 9 * dy, (a.y + b.y) / 2 + 9 * dx};
        }
        if (weights && detail) {
            char text[32];
            std::snprintf(text, sizeof text, "%.3g", road.cost);
            const float half = ImGui::CalcTextSize(text).x / 2;
            draw->AddRectFilled({label.x-half-2, label.y-9}, {label.x+half+2, label.y+9}, ink);
            draw->AddText({label.x-half, label.y-8}, IM_COL32(201,218,244,255), text);
        }
    }

    const Run* run = runs[active] ? &*runs[active] : nullptr;
    const auto* path = run && step == int(run->history.size()) && run->sample.result.route
                       ? &run->sample.result.route->path : nullptr;
    auto position = [&](ID id) { return screen(graph.get_vertex_value(id)->get()); };
    if (path) {
        for (ID i = 1; i < path->size(); ++i)
            draw->AddLine(position((*path)[i-1]), position((*path)[i]), route_color, 4);
    }

    std::optional<ID> hit;
    float nearest = std::max(7.f, radius);
    auto node = [&](ID id, ImVec2 p, ImU32 color, float r) {
        if (id == ID(start)) color = start_color;
        if (id == ID(goal)) color = goal_color;
        draw->AddCircleFilled(p, r, color, r < 5 ? 6 : 24);
        if (ids && r >= 9 && !simple) {
            char text[32];
            std::snprintf(text, sizeof text, "%zu", id);
            const float font = std::min(15.f, 1.85f * r * ImGui::GetFontSize() / ImGui::CalcTextSize(text).x);
            const float half = ImGui::CalcTextSize(text).x * font / ImGui::GetFontSize() / 2;
            draw->AddText(ImGui::GetFont(), font, {p.x-half, p.y-font/2}, ink, text);
        }
    };
    graph.for_each_vertex([&](ID id, const Point& point) {
        const ImVec2 p = screen(point);
        if (p.x < origin.x - radius || p.x > end.x + radius ||
            p.y < origin.y - radius || p.y > end.y + radius) return;
        if (hover) {
            const float d = std::hypot(io.MousePos.x - p.x, io.MousePos.y - p.y);
            if (d <= nearest) { nearest = d; hit = id; }
        }
        ImU32 color = IM_COL32(185, 205, 229, 255);
        if (run && explored) {
            const auto first = run->first_step.find(id);
            if (first && first->get() <= step) color = visited_color;
        }
        node(id, p, color, radius);
    });
    if (path) {
        for (ID i = 0; i < path->size(); ++i)
            node((*path)[i], position((*path)[i]), route_color, radius);
    }
    for (int id : {start, goal}) {
        if (!graph.contains_vertex(id)) continue;
        const ImVec2 p = position(id);
        const float r = std::max(6.f, radius);
        node(id, p, 0, r);
        draw->AddCircle(p, r + 3, id == start ? start_color : goal_color, 32, 1.8f);
    }
    if (run && step > 0 && step < int(run->history.size()))
        draw->AddCircle(position(run->history[step-1]), radius+4, route_color, 24, 2.5f);
    if (!n) draw->AddText({origin.x+20, origin.y+18}, start_color, "Двойной клик добавит вершину");
    if (simple) draw->AddText({origin.x+12, origin.y+8}, route_color, "Упрощённый вид · дуги скрыты");
    draw->PopClipRect();

    // only mutate the graph after traversal so no borrowed vertex or arc can be invalidated
    if (hit) {
        const ID id = *hit;
        const Point p = graph.get_vertex_value(id)->get();
        ImGui::SetTooltip("ID %zu    (%.3g, %.3g)\nВходящих: %zu   Исходящих: %zu", id, p.x, p.y,
                          graph.in_degree(id).value(), graph.out_degree(id).value());
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            vertex = static_cast<int>(id);
            point = p;
            if (io.KeyShift) goal = to = vertex;
            else start = from = vertex;
            reset_search();
            message.clear();
        }
    } else if (hover && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        vertex = 0;
        while (graph.contains_vertex(vertex)) ++vertex;
        point = {center.x + (io.MousePos.x - middle.x - pan.x) / scale,
                 center.y + (io.MousePos.y - middle.y - pan.y) / scale};
        if (std::abs(point.x) > 1e9 || std::abs(point.y) > 1e9) {
            message = "Точка за пределами координат.";
            return;
        }
        graph.add_vertex(vertex, point);
        // keep the camera fixed while the user places consecutive vertices
        const Point old_center = center;
        changed(false);
        zoom = static_cast<float>(scale / fit_scale());
        pan.x += float((center.x - old_center.x) * scale);
        pan.y += float((center.y - old_center.y) * scale);
    }
}
