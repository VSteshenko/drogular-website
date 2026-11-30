#pragma once

#include "demo_runtime/demo_session_registry.hpp"
#include "data/mini_store_store.hpp"

#include <drogular/action_context.hpp>
#include <drogular/render_context.hpp>
#include <drogular/session.hpp>

#include <memory>
#include <stdexcept>
#include <string_view>

namespace website::demo_runtime {

inline constexpr std::string_view demoSessionCookie = "dg_demo_sid";

// Both store mutations and cart writes belong to the same visitor lease.
// A Reset recreates this entire object, including its cart/session values.
struct MiniStoreDemoState {
    std::shared_ptr<MiniStoreStore> store = std::make_shared<MiniStoreStore>();
    std::shared_ptr<drogular::Session> cart = std::make_shared<drogular::Session>();
};

using MiniStoreDemoSessions = DemoSessionRegistry<MiniStoreDemoState>;

template <class Context>
std::shared_ptr<MiniStoreDemoState> demoState(Context& context) {
    const auto token = context.cookie(std::string(demoSessionCookie));
    if (!token || !MiniStoreDemoSessions::validToken(*token)) {
        return nullptr;
    }
    auto sessions = context.template service<MiniStoreDemoSessions>();
    return sessions ? sessions->find(*token) : nullptr;
}

template <class Context>
std::shared_ptr<MiniStoreStore> demoStore(Context& context) {
    auto state = demoState(context);
    if (!state) {
        throw std::runtime_error("Mini Store demo session is missing or expired");
    }
    return state->store;
}

template <class Context>
std::shared_ptr<drogular::Session> demoCartSession(Context& context) {
    auto state = demoState(context);
    if (!state) {
        throw std::runtime_error("Mini Store demo session is missing or expired");
    }
    return state->cart;
}

} // namespace website::demo_runtime
