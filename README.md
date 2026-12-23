# Лабораторная работа №3. Графы и кратчайшие пути

Выбраны варианты М-1.1, М-2.2.1, М-2.2.2, М-3.1 и М-3.4. Суммарный рейтинг — 35 при совместном зачёте М-2.2.1 и М-2.2.2.

Граф хранит вершины в `AVLTree<ID, Vertex>`, исходящие дуги — в `DynamicArray<Arc>`, входящие связи — в обратном индексе `DynamicArray<ID>`. Веса хранятся в исходящих дугах. Дейкстра и A* используют общее ядро на `AvlDict` и очереди с приоритетами с пользовательскими агрегацией и сравнением весов.

## Документация

- [Тематика, архитектура, контракты и план реализации](docs/design.md).
- [Архитектурные решения и открытые вопросы](docs/decisions.md).

## Структура проекта

| Каталог | Назначение |
| --- | --- |
| `include/containers/` | `DynamicArray` и `ArraySequence` из ЛР №2, `Sequence<T>`, `Queue`, `BinaryHeap` и `PriorityQueue`. |
| `include/tree/` | Переиспользуемое `AVLTree` для хранения вершин и поиска по произвольному ID. |
| `include/dictionaries/` | `IDict` и `AvlDict` из ЛР №2 для хранения состояний поиска. |
| `include/graph/` | Обобщённый взвешенный ориентированный граф и его публичные операции. |
| `include/algorithms/` | Общее ядро Дейкстры и A*, типы результатов и статистика поиска. |
| `include/generators/` | Генерация графов заданной топологии, размера и плотности. |
| `src/gui/` | Приложение на Dear ImGui для создания и просмотра графов, выбора алгоритма и визуализации поиска. |
| `benchmarks/` | Сравнение времени алгоритмов на одинаковых входных данных и экспорт в CSV. |
| `tests/` | Подключение GoogleTest и каталог для тестов структур данных и алгоритмов. |

## Сборка и тестирование

Требуются CMake 3.21 или новее и компилятор с поддержкой C++23.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

CMake использует установленный GoogleTest или загружает версию 1.17.0.
Для конфигурации без GoogleTest передайте `-DBUILD_TESTING=OFF`.
Цель `nds_lab3_heap_tests` содержит 16 тестов бинарной кучи, `nds_lab3_sequence_tests` — 8 тестов последовательностей, `nds_lab3_array_tests` — 6 тестов динамического массива, `nds_lab3_priority_queue_tests` — 16 тестов очереди с приоритетами, `nds_lab3_graph_tests` — 15 тестов ориентированного графа, `nds_lab3_search_tests` — 14 тестов поиска, `nds_lab3_generator_tests` — 13 тестов генераторов. Цели приложения и бенчмарков будут добавлены на соответствующих этапах.

## Генерация графов

Подключите `generators/graph_generator.hpp` и цель CMake `nds_lab3_generators`. Пример для поиска между краями одной строки решётки из 10 000 вершин с единичными весами.

```cpp
const auto graph = generators::generate({
    .topology = generators::Topology::Grid, .width = 100, .height = 100
});
auto heuristic = [&](std::size_t a, std::size_t b) {
    return generators::distance(graph.get_vertex_value(a)->get(), graph.get_vertex_value(b)->get());
};
const auto d = graph.dijkstra(5000, 5099, 0.0, std::plus<>{});
const auto a = graph.a_star(5000, 5099, 0.0, std::plus<>{}, heuristic);
```

Оба маршрута имеют стоимость 99. Для сравнения объёма работы используйте поля `statistics.expanded_vertices` и `statistics.examined_arcs`. [Топологии, параметры и ограничения](docs/design.md#7-генерация-тестирование-измерения-и-gui).
