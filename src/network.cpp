#include "network/network.hpp"
#include "graph/directed_graph.hpp"

#include <algorithm>
#include <functional>
#include <stdexcept>

namespace network {

void Network::set_delay(std::size_t i, int ms) {
    if (ms < 1 || ms > 100) throw std::out_of_range("delay must be 1..100 ms");
    links_.at(i).delay = ms;
}

std::optional<Route> Network::route(std::size_t from, std::size_t to) const {
    // Rebuild only on a user action. Disabled cables remain in the diagram.
    DirectedGraph<std::string, Device, double> graph;
    std::array<std::string, devices.size()> ids;
    for (std::size_t i = 0; i < devices.size(); ++i) {
        ids[i] = ip(i);
        graph.add_vertex(ids[i], devices[i]);
    }
    for (const auto& link : links_) {
        if (!link.enabled) continue;
        graph.add_arc(ids[link.a], ids[link.b], link.delay);
        graph.add_arc(ids[link.b], ids[link.a], link.delay);
    }
    const auto result = graph.dijkstra(ids.at(from), ids.at(to), 0.0, std::plus<>{});
    if (!result.route) return std::nullopt;

    Route route;
    int time = 0;
    const auto& path = result.route->path;
    for (std::size_t i = 0; i < path.size(); ++i) {
        if (i) time += static_cast<int>(graph.get_arc_weight(path[i-1], path[i]).value().get());
        const auto index = std::ranges::find(ids, path[i]) - ids.begin();
        route.hops[route.size++] = {static_cast<std::size_t>(index), time};
    }
    return route;
}

} // namespace network
