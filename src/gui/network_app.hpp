#pragma once

#include "network/network.hpp"

struct ImFont;

class NetworkApp {
public:
    void draw(ImFont& heading);

private:
    network::Network net;
    std::size_t source = 0, target = 4, editing = 0;
    std::optional<network::Route> route = net.route(source, target);
    // No packet, in transit, or delivered at the last hop.
    std::optional<float> elapsed_ms;

    void recalculate();
    void endpoint(const char* label, std::size_t& index);
    void diagram();
};
