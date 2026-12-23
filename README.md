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
Цель `nds_lab3_heap_tests` содержит 16 тестов бинарной кучи, `nds_lab3_sequence_tests` — 8 тестов последовательностей, `nds_lab3_array_tests` — 6 тестов динамического массива, `nds_lab3_priority_queue_tests` — 16 тестов очереди с приоритетами, `nds_lab3_graph_tests` — 15 тестов ориентированного графа, `nds_lab3_search_tests` — 14 тестов поиска, `nds_lab3_generator_tests` — 13 тестов генераторов. Цель приложения будет добавлена на этапе разработки GUI.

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

## Сравнение Дейкстры и A*

Запуск из корня проекта в режиме Release. Для графиков достаточно Python и Matplotlib. Окружение Python создаётся один раз.

```sh
cmake -S . -B build-release -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-release --target nds_lab3_benchmark -j 4
./build-release/benchmarks/nds_lab3_benchmark
uv venv --python 3.13 build-release/plots-env
uv pip install --python build-release/plots-env/bin/python -r benchmarks/requirements.txt
build-release/plots-env/bin/python benchmarks/plot_results.py
```

Обе программы принимают необязательный первый аргумент с путём к CSV. По умолчанию C++ перезаписывает [search.csv](benchmarks/results/search.csv), Python сохраняет рядом четыре PNG.

| График | Условия |
| --- | --- |
| [Размер](benchmarks/results/size.png) | Квадратные решётки от 10×10 до 200×200, путь между краями средней строки |
| [Плотность](benchmarks/results/density.png) | 500 вершин, вероятность дуги от 0,01 до 0,8, маршрут 0 → 499. На оси X фактическая плотность |
| [Топология](benchmarks/results/topology.png) | Восемь графов по 400 вершин, маршрут 1 → 201 |
| [Большие графы](benchmarks/results/large.png) | Решётка и сильно связный случайный граф от 1 000 до 250 000 вершин, маршрут от 0 до последней вершины |

Каждый сценарий использует один граф и одну пару вершин, seed 42, веса равны расстояниям. После прогрева алгоритмы выполняют по пять поисков с чередованием очерёдности. Время включает эвристику и восстановление маршрута. Генерация и запись CSV выполняются за пределами таймера. Для каждой пары проверяются достижимость и совпадение стоимости с допуском на округление.

Одна строка CSV соответствует одному измерению. В ней есть параметры, время в миллисекундах, достижимость, стоимость, число вершин маршрута и все счётчики SearchStatistics. На графиках показаны медианы. Повторы характеризуют разброс времени одного запроса. Для обобщения на другие маршруты и случайные графы потребуются дополнительные пары и seed.
