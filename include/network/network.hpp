#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace network {

enum class Kind { Computer, Router, Server };

struct Device {
    const char* name;
    Kind kind;
    float x, y;  // normalized coordinates on the network diagram
};

struct Link {
    std::size_t a, b;
    int delay;
    bool enabled = true;

    bool connects(std::size_t u, std::size_t v) const {
        return (a == u && b == v) || (a == v && b == u);
    }
};

struct Hop {
    std::size_t device;
    int arrival_ms;
};

inline constexpr std::array devices{
    Device{"ПК-1", Kind::Computer, 0, .22f},
    Device{"R1", Kind::Router, .25f, .14f},
    Device{"R2", Kind::Router, .50f, .14f},
    Device{"R3", Kind::Router, .75f, .14f},
    Device{"Web", Kind::Server, 1, .22f},
    Device{"ПК-2", Kind::Computer, 0, .78f},
    Device{"R4", Kind::Router, .25f, .86f},
    Device{"R5", Kind::Router, .50f, .86f},
    Device{"R6", Kind::Router, .75f, .86f},
    Device{"БД", Kind::Server, 1, .78f}
};

inline std::string ip(std::size_t index) {
    return "192.168.1." + std::to_string(index + 1);
}

struct Route {
    // Positive delays guarantee a simple shortest path, including the start.
    std::array<Hop, devices.size()> hops{};
    std::size_t size = 0;
    int duration() const { return hops[size - 1].arrival_ms; }
};

class Network {
    std::array<Link, 13> links_{{
        {0,1,2}, {1,2,3}, {2,3,4}, {3,4,2},
        {5,6,2}, {6,7,3}, {7,8,2}, {8,9,1},
        {1,6,5}, {2,7,4}, {3,8,3}, {1,7,4}, {7,3,5}
    }};

public:
    const auto& links() const { return links_; }
    void toggle(std::size_t i) { auto& link = links_.at(i); link.enabled = !link.enabled; }
    void set_delay(std::size_t i, int ms);
    std::optional<Route> route(std::size_t from, std::size_t to) const;
};

} // namespace network
