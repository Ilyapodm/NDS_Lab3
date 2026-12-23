#include "graph_app.hpp"
#include "palette.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr const char* types[] = {"Цепь", "Цикл", "Звезда", "Колесо", "Полный граф",
                                 "Решётка", "Случайный", "Сильно связный"};
constexpr const char* algorithms[] = {"Дейкстра", "A*"};
constexpr ImVec4 gold{1, 0.77f, 0.32f, 1};

bool primary(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Button, palette::accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, palette::accent_hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, palette::accent_hover);
    ImGui::PushStyleColor(ImGuiCol_Text, palette::background);
    const bool pressed = ImGui::Button(text, {-1, 33});
    ImGui::PopStyleColor(4);
    return pressed;
}

void title(const char* text) {
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(palette::accent, "%s", text);
}

}  // namespace

GraphApp::GraphApp() {
    generate();
    // start with a route that turns so both searches are easy to compare on launch
    start = 34;
    goal = 152;
    run(0);
    run(1);
}

void GraphApp::reset_search() {
    runs[0].reset();
    runs[1].reset();
    playing = false;
    step = 0;
    elapsed = 0;
}

void GraphApp::generate() {
    using generators::Topology;
    config.topology = static_cast<Topology>(topology);
    const bool grid = config.topology == Topology::Grid;
    // bound synchronous work in the editor. the standalone benchmark has no gui limits.
    int limit = 50000;
    if (config.topology == Topology::Complete) limit = 500;
    if (config.topology == Topology::Random) limit = 800;
    if (config.topology == Topology::Star || config.topology == Topology::Wheel) limit = 5000;
    if (grid ? (width < 1 || height < 1 || width > limit / height) : (count < 1 || count > limit)) {
        message = "Допустимо от 1 до " + std::to_string(limit) + " вершин.";
        return;
    }
    config.vertex_count = count;
    config.width = width;
    config.height = height;
    config.extra_arcs = std::clamp(attempts, 0, 10);
    config.probability = probability;
    config.max_weight_factor = factor;
    try {
        graph = generators::generate(config);
    } catch (const std::exception& e) {
        message = e.what();
        return;
    }
    start = grid ? (height / 2) * width : 0;
    goal = grid ? start + width - 1 : count / 2;
    if (grid && width == 1) { start = 0; goal = height - 1; }
    if (config.topology == Topology::Star || config.topology == Topology::Wheel) {
        if (count > 2) { start = 1; goal = count - 1; }
    }
    vertex = static_cast<int>(graph.vertex_count());
    changed(true);
}

void GraphApp::draw_generator() {
    ImGui::SetNextItemWidth(-1);
    ImGui::Combo("##type", &topology, types, IM_ARRAYSIZE(types));
    using generators::Topology;
    const auto type = static_cast<Topology>(topology);
    if (type == Topology::Grid) {
        ImGui::InputInt("Ширина", &width);
        ImGui::InputInt("Высота", &height);
    } else {
        ImGui::InputInt("Вершины", &count);
    }
    if (type == Topology::Random)
        ImGui::SliderFloat("Вероятность", &probability, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    if (type == Topology::RandomConnected)
        ImGui::SliderInt("Попытки", &attempts, 0, 10, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::InputScalar("Seed", ImGuiDataType_U32, &config.seed);
    ImGui::SliderFloat("Вес до", &factor, 1, 5, "× %.2f", ImGuiSliderFlags_AlwaysClamp);
    if (primary("Сгенерировать")) generate();
}

void GraphApp::draw_editor() {
    ImGui::InputInt("ID вершины", &vertex);
    ImGui::InputDouble("X", &point.x, 0, 0, "%.3f");
    ImGui::InputDouble("Y", &point.y, 0, 0, "%.3f");
    if (ImGui::Button("Добавить", {130, 0})) {
        if (vertex < 0 || !std::isfinite(point.x) || !std::isfinite(point.y) ||
            std::abs(point.x) > 1e9 || std::abs(point.y) > 1e9)
            message = "Нужны ID ≥ 0 и координаты в пределах ±10⁹.";
        else if (graph.add_vertex(vertex, point)) changed(true);
        else message = "Этот ID уже занят.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Удалить", {-1, 0})) {
        if (graph.remove_vertex(vertex)) changed(true);
        else message = "Вершина не найдена.";
    }
    title("ДУГИ");
    ImGui::InputInt("От", &from);
    ImGui::InputInt("До", &to);
    ImGui::InputDouble("Вес", &weight, 0, 0, "%.4f");
    ImGui::Checkbox("Оба направления", &both);
    // validate both directions before changing either one
    enum class Edit { Add, Update, Remove };
    auto edit = [&](Edit action) {
        if (!graph.contains_vertex(from) || !graph.contains_vertex(to)) {
            message = "Укажите существующие вершины.";
            return;
        }
        if (action != Edit::Remove && (!std::isfinite(weight) || weight < 0 || weight > 1e100)) {
            message = "Допустим вес от 0 до 1e100.";
            return;
        }
        const bool reverse = both && from != to;
        const bool expected = action != Edit::Add;
        if (graph.contains_arc(from, to) != expected ||
            (reverse && graph.contains_arc(to, from) != expected)) {
            message = expected ? "Проверьте наличие выбранных дуг." : "Такая дуга уже есть.";
            return;
        }
        auto apply = [&](ID a, ID b) {
            if (action == Edit::Add) graph.add_arc(a, b, weight);
            if (action == Edit::Update) graph.set_arc_weight(a, b, weight);
            if (action == Edit::Remove) graph.remove_arc(a, b);
        };
        apply(from, to);
        if (reverse) apply(to, from);
        changed(false);
    };
    if (ImGui::Button("Добавить дугу", {-1, 0})) edit(Edit::Add);
    if (ImGui::Button("Изменить вес", {145, 0})) edit(Edit::Update);
    ImGui::SameLine();
    if (ImGui::Button("Удалить##arc", {-1, 0})) edit(Edit::Remove);
    if (graph.contains_vertex(vertex) && ImGui::TreeNode("Исходящие дуги по ID")) {
        ImGui::BeginChild("adjacent", {0, 95});
        graph.for_each_outgoing_arc(vertex, [&](ID id, double cost) {
            ImGui::Text("%d → %zu    %.6g", vertex, id, cost);
        });
        ImGui::EndChild();
        ImGui::TreePop();
    }
}

void GraphApp::select(int algorithm) {
    active = algorithm;
    step = static_cast<int>(runs[active]->history.size());
    playing = false;
    elapsed = 0;
}

void GraphApp::run(int algorithm) {
    if (!graph.contains_vertex(start) || !graph.contains_vertex(goal)) {
        message = "Выберите существующие начало и цель.";
        return;
    }
    message.clear();
    Run& result = runs[algorithm].emplace();
    result.sample = search_measurement::measure(graph, start, goal, algorithm == 1, geometric);
    // record a separate replay so allocations for the timeline never enter the timing
    auto record = [&](ID id) {
        result.history.push_back(id);
        if (!result.first_step.find(id))
            result.first_step.insert(id, static_cast<int>(result.history.size()));
    };
    search_measurement::search(graph, start, goal, algorithm == 1, geometric, record);
    select(algorithm);
}

void GraphApp::draw_search() {
    title("ПОИСК ПУТИ");
    if (ImGui::InputInt("Начало", &start)) reset_search();
    if (ImGui::InputInt("Цель", &goal)) reset_search();
    if (!geometric) ImGui::TextWrapped("Вес меньше расстояния. Для A* используется h = 0.");
    if (ImGui::Button("Дейкстра", {135, 31})) run(0);
    ImGui::SameLine();
    if (ImGui::Button("A*", {-1, 31})) run(1);
    if (primary("Сравнить алгоритмы")) { run(0); run(1); }
    if (ImGui::Button("Сбросить результат", {-1, 0})) { reset_search(); message.clear(); }
    title("ОТОБРАЖЕНИЕ");
    ImGui::Checkbox("ID вершин", &ids);
    ImGui::SameLine(158);
    ImGui::Checkbox("Веса", &weights);
    ImGui::Checkbox("Раскрытые", &explored);
    ImGui::SameLine(158);
    ImGui::Checkbox("Стрелки", &arrows);
    ImGui::Spacing();
    ImGui::TextDisabled("ЛКМ  ·  начало     Shift + ЛКМ  ·  цель");
    ImGui::TextDisabled("Колесо  ·  масштаб     ПКМ  ·  сдвиг");
    ImGui::TextDisabled("Двойной клик  ·  новая вершина");
}

void GraphApp::draw_playback() {
    if (!runs[active]) {
        ImGui::TextDisabled("Запустите поиск, чтобы просмотреть историю раскрытия вершин.");
        return;
    }
    const int total = static_cast<int>(runs[active]->history.size());
    if (playing) {
        elapsed += ImGui::GetIO().DeltaTime * speed;
        step = std::min(total, step + static_cast<int>(elapsed));
        elapsed -= std::floor(elapsed);
        if (step == total) playing = false;
    }
    ImGui::BeginDisabled(total == 0);
    if (ImGui::Button("Сначала")) { step = 0; playing = false; elapsed = 0; }
    ImGui::SameLine();
    if (ImGui::Button(playing ? "Пауза" : "Пуск", {75, 0})) {
        if (step == total) step = 0;
        playing = !playing;
    }
    ImGui::SameLine();
    if (ImGui::Button("Шаг")) { playing = false; step = std::min(step + 1, total); }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 160);
    char format[64];
    std::snprintf(format, sizeof format, "%%d / %d", total);
    if (ImGui::SliderInt("##step", &step, 0, total, format, ImGuiSliderFlags_AlwaysClamp)) playing = false;
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##speed", &speed, 1, 5000, "%.0f шаг/с", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    ImGui::EndDisabled();
}

void GraphApp::draw_results() {
    // the longer bar is the larger of the two expansion counts
    const auto max_expanded = runs[0] && runs[1] ?
        std::max(runs[0]->sample.result.statistics.expanded_vertices,
                 runs[1]->sample.result.statistics.expanded_vertices) : 0;
    if (ImGui::BeginTable("results", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        for (auto name : {"Алгоритм", "Стоимость", "Время, мс", "Раскрыто", "Дуги", "Релаксации"})
            ImGui::TableSetupColumn(name);
        ImGui::TableHeadersRow();
        for (int i = 0; i < 2; ++i) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(!runs[i]);
            if (ImGui::Selectable(algorithms[i], runs[i] && i == active, ImGuiSelectableFlags_SpanAllColumns))
                select(i);
            ImGui::EndDisabled();
            if (!runs[i]) continue;
            const auto& sample = runs[i]->sample;
            const auto& stats = sample.result.statistics;
            ImGui::TableNextColumn();
            if (sample.result.route) ImGui::Text("%.6g", sample.result.route->cost);
            else ImGui::TextUnformatted("Нет пути");
            ImGui::TableNextColumn(); ImGui::Text("%.4f", sample.time_ms);
            ImGui::TableNextColumn();
            if (max_expanded) {
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float fraction = float(stats.expanded_vertices) / float(max_expanded);
                ImGui::GetWindowDrawList()->AddRectFilled(p,
                    {p.x + fraction * ImGui::GetContentRegionAvail().x, p.y + ImGui::GetFontSize()},
                    i == 0 ? IM_COL32(60, 129, 233, 100) : IM_COL32(40, 188, 165, 100), 3);
            }
            ImGui::Text("%zu", stats.expanded_vertices);
            ImGui::TableNextColumn(); ImGui::Text("%zu", stats.examined_arcs);
            ImGui::TableNextColumn(); ImGui::Text("%zu", stats.successful_relaxations);
        }
        ImGui::EndTable();
    }
    if (!runs[active]) return;
    const auto& route = runs[active]->sample.result.route;
    if (!route) { ImGui::TextColored(gold, "Цель недостижима"); return; }
    ImGui::TextColored(gold, "Вершин в пути   %zu", route->path.size());
    ImGui::SameLine();
    ImGui::BeginChild("path", {-1, 39}, 0, ImGuiWindowFlags_HorizontalScrollbar);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>((route->path.size() + 11) / 12));
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            std::string line;
            for (ID i = row * 12; i < std::min(route->path.size(), ID(row + 1) * 12); ++i) {
                if (i) line += " → ";
                line += std::to_string(route->path[i]);
            }
            ImGui::TextUnformatted(line.c_str());
        }
    }
    ImGui::EndChild();
}

void GraphApp::draw(ImFont& heading) {
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("Graph Lab", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    ImGui::PushFont(&heading, 24);
    ImGui::TextColored(palette::accent, "Графы");
    ImGui::PopFont();
    ImGui::SameLine(125);
    ImGui::TextDisabled("ЛР 03    /    Кратчайшие пути");
    ImGui::SameLine(378);
    ImGui::Text("Вершины   %zu     ·     Дуги   %zu", graph.vertex_count(), graph.arc_count());
    if (!message.empty()) {
        ImGui::SameLine();
        ImGui::TextColored(palette::error, "%s", message.c_str());
    }
    ImGui::BeginChild("sidebar", {318, 0}, ImGuiChildFlags_Borders);
    ImGui::PushItemWidth(145);
    if (ImGui::BeginTabBar("mode")) {
        if (ImGui::BeginTabItem("Генератор")) { draw_generator(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Редактор")) { draw_editor(); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
    if (ImGui::Button("Очистить граф", {-1, 0})) {
        graph.clear();
        start = from = vertex = 0;
        goal = to = 1;
        point = {};
        weight = 1;
        changed(true);
    }
    draw_search();
    ImGui::PopItemWidth();
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("workspace", {0, 0});
    ImGui::BeginChild("map", {0, -157}, ImGuiChildFlags_Borders);
    ImGui::TextColored(palette::accent, "● Начало");
    ImGui::SameLine(); ImGui::TextColored(palette::error, "● Цель");
    ImGui::SameLine(); ImGui::TextColored(gold, "━ Путь");
    ImGui::SameLine(); ImGui::TextColored({0.38f, 0.67f, 1, 1}, "● Раскрыто");
    if (runs[active]) {
        ImGui::SameLine();
        ImGui::TextDisabled("  /  %s", algorithms[active]);
    }
    ImGui::SameLine(ImGui::GetWindowWidth() - 114);
    if (ImGui::Button("Вписать", {95, 0})) { zoom = 1; pan = {}; }
    draw_canvas();
    draw_playback();
    ImGui::EndChild();
    ImGui::BeginChild("summary", {0, 0}, ImGuiChildFlags_Borders);
    draw_results();
    ImGui::EndChild();
    ImGui::EndChild();
    ImGui::End();
}
