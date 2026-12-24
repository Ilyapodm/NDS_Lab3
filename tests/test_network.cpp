#include "network/network.hpp"
#include <gtest/gtest.h>

TEST(Network, FailureAndRecovery) {
    network::Network net;
    auto path = net.route(0, 4);
    ASSERT_TRUE(path);
    ASSERT_EQ(path->size, 5u);
    EXPECT_EQ(path->duration(), 11);
    EXPECT_EQ(path->hops[2].device, 2u);
    EXPECT_EQ(path->hops[2].arrival_ms, 5);
    net.toggle(1);
    path = net.route(0, 4);
    ASSERT_TRUE(path);
    EXPECT_EQ(path->duration(), 13);
    EXPECT_EQ(path->hops[2].device, 7u);
    net.toggle(0);
    EXPECT_FALSE(net.route(0, 4));
    EXPECT_FALSE(net.route(4, 0));
    net.toggle(0);
    net.toggle(1);
    EXPECT_EQ(net.route(4, 0).value().duration(), 11);
}

TEST(Network, DelayAndLocalDelivery) {
    network::Network net;
    net.set_delay(1, 50);
    EXPECT_EQ(net.route(0, 4).value().duration(), 13);
    EXPECT_EQ(net.route(4, 0).value().duration(), 13);
    EXPECT_EQ(net.route(4, 4).value().duration(), 0);
    EXPECT_THROW(net.set_delay(1, 0), std::out_of_range);
    EXPECT_THROW(net.set_delay(1, 101), std::out_of_range);
}
