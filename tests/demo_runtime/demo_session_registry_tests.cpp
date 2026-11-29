#include "demo_runtime/demo_session_registry.hpp"

// Compile this suite against the *pinned Drogular example*, not a duplicated
// version of MiniStoreStore in the Website repository.
#include "data/mini_store_store.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <latch>
#include <string>
#include <thread>
#include <vector>

namespace {

using Registry = website::demo_runtime::DemoSessionRegistry<MiniStoreStore>;

TEST(DemoSessionRegistryTests, SecureTokensHaveFullEntropySizedEncoding) {
    const auto a = website::demo_runtime::generateSecureToken();
    const auto b = website::demo_runtime::generateSecureToken();
    EXPECT_TRUE(Registry::validToken(a));
    EXPECT_TRUE(Registry::validToken(b));
    EXPECT_NE(a, b);
    EXPECT_FALSE(Registry::validToken("guest"));
    EXPECT_FALSE(Registry::validToken(std::string(64, 'Z')));
    EXPECT_FALSE(Registry::validToken(std::string(1024, 'a')));
}

TEST(DemoSessionRegistryTests, VisitorsHaveDistinctMutableMiniStores) {
    Registry sessions;
    auto alice = sessions.start();
    auto bob = sessions.start();
    ASSERT_TRUE(alice);
    ASSERT_TRUE(bob);
    ASSERT_NE(alice->token, bob->token);
    ASSERT_NE(alice->store, bob->store);

    auto aliceProduct = alice->store->product(1);
    auto bobProduct = bob->store->product(1);
    ASSERT_TRUE(aliceProduct);
    ASSERT_TRUE(bobProduct);
    const int originalStock = bobProduct->stock;
    aliceProduct->stock = 1;
    ASSERT_TRUE(alice->store->saveProduct(*aliceProduct));
    EXPECT_EQ(sessions.find(alice->token)->product(1)->stock, 1);
    EXPECT_EQ(sessions.find(bob->token)->product(1)->stock, originalStock);

    const auto order = alice->store->placeOrder(
        {"Visitor A", "visitor-a@example.test"}, {{1, 1}}, "en");
    ASSERT_TRUE(order);
    EXPECT_EQ(bob->store->orders().size() + 1, alice->store->orders().size());
    EXPECT_FALSE(sessions.find(std::string(64, 'f')));
}

TEST(DemoSessionRegistryTests, ResetOnlyAffectsOneVisitorAndKeepsExpiry) {
    auto now = Registry::Clock::now();
    Registry sessions({2, std::chrono::minutes{10}}, [] { return std::make_shared<MiniStoreStore>(); }, [&] { return now; });
    auto a = sessions.start();
    auto b = sessions.start();
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    auto product = a->store->product(1).value();
    product.stock = 0;
    ASSERT_TRUE(a->store->saveProduct(product));
    const auto bStore = b->store;
    now += std::chrono::minutes{9};
    ASSERT_TRUE(sessions.reset(a->token));
    EXPECT_NE(sessions.find(a->token), a->store);
    EXPECT_EQ(sessions.find(a->token)->product(1)->stock, bStore->product(1)->stock);
    EXPECT_EQ(sessions.find(b->token), bStore);
    now += std::chrono::minutes{2};
    EXPECT_EQ(sessions.find(a->token), nullptr);
    EXPECT_EQ(sessions.find(b->token), nullptr);
    EXPECT_FALSE(sessions.reset(a->token));
}

TEST(DemoSessionRegistryTests, CapacityIsBoundedAndExpiredSessionsAreReclaimed) {
    auto now = Registry::Clock::now();
    Registry sessions({1, std::chrono::seconds{20}}, [] { return std::make_shared<MiniStoreStore>(); }, [&] { return now; });
    const auto first = sessions.start();
    ASSERT_TRUE(first);
    EXPECT_FALSE(sessions.start());
    EXPECT_EQ(sessions.activeCount(), 1u);
    now += std::chrono::seconds{21};
    EXPECT_EQ(sessions.cleanup(), 1u);
    EXPECT_FALSE(sessions.find(first->token));
    EXPECT_TRUE(sessions.start());
    EXPECT_EQ(sessions.activeCount(), 1u);
}

TEST(DemoSessionRegistryTests, InvalidTokensAndClosedSessionsNeverReopen) {
    Registry sessions;
    const auto a = sessions.start();
    ASSERT_TRUE(a);
    EXPECT_FALSE(sessions.find(""));
    EXPECT_FALSE(sessions.reset("not-a-token"));
    EXPECT_FALSE(sessions.close("not-a-token"));
    EXPECT_TRUE(sessions.close(a->token));
    EXPECT_FALSE(sessions.close(a->token));
    EXPECT_FALSE(sessions.find(a->token));
}

TEST(DemoSessionRegistryTests, DuplicateTokenDoesNotReplaceAnExistingSession) {
    const std::string fixedToken(64, 'a');
    Registry sessions({2, std::chrono::minutes{5}},
                      [] { return std::make_shared<MiniStoreStore>(); },
                      [] { return Registry::Clock::now(); },
                      [=] { return fixedToken; });
    const auto first = sessions.start();
    ASSERT_TRUE(first);
    EXPECT_FALSE(sessions.start());
    EXPECT_EQ(sessions.activeCount(), 1u);
    EXPECT_EQ(sessions.find(fixedToken), first->store);
}

TEST(DemoSessionRegistryTests, RejectsInvalidExpiryConfiguration) {
    EXPECT_THROW((Registry({1, Registry::Clock::duration::zero()})), std::invalid_argument);
}

TEST(DemoSessionRegistryTests, ConcurrentVisitorsNeverShareState) {
    constexpr int visitors = 8;
    Registry sessions({visitors, std::chrono::minutes{5}});
    std::vector<Registry::StartedSession> entries;
    for (int i = 0; i < visitors; ++i) {
        auto started = sessions.start();
        ASSERT_TRUE(started);
        entries.push_back(*started);
    }
    std::latch gate(visitors);
    std::vector<std::thread> workers;
    for (int i = 0; i < visitors; ++i) {
        workers.emplace_back([&, i] {
            gate.count_down();
            gate.wait();
            auto store = sessions.find(entries[i].token);
            for (int n = 0; n < 50; ++n) {
                auto product = store->product(1).value();
                product.stock = i + 1;
                store->saveProduct(product);
            }
        });
    }
    for (auto& thread : workers) {
        thread.join();
    }
    for (int i = 0; i < visitors; ++i) {
        ASSERT_TRUE(sessions.find(entries[i].token));
        EXPECT_EQ(sessions.find(entries[i].token)->product(1)->stock, i + 1);
    }
}

} // namespace
