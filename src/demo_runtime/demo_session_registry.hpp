#pragma once

#include "demo_runtime/secure_token.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace website::demo_runtime {

// A single-process, bounded, ephemeral in-memory registry. It is intended for
// use in an independent Mini Store Demo Runtime, NOT the Website web process.
// Each token owns its own state instance; no global MiniStoreStore singleton.
// Restarting the runtime intentionally discards all sessions.
template <typename Store>
class DemoSessionRegistry {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    using ClockFunction = std::function<TimePoint()>;
    using TokenFunction = std::function<std::string()>;
    using StoreFactory = std::function<std::shared_ptr<Store>()>;

    struct Limits {
        std::size_t maxActiveSessions = 32;
        Clock::duration ttl = std::chrono::minutes{30};
    };

    struct StartedSession {
        std::string token;
        std::shared_ptr<Store> store;
    };

    explicit DemoSessionRegistry(
        Limits limits = {},
        StoreFactory storeFactory = [] { return std::make_shared<Store>(); },
        ClockFunction clock = [] { return Clock::now(); },
        TokenFunction token = generateSecureToken)
        : limits_(limits), storeFactory_(std::move(storeFactory)),
          clock_(std::move(clock)), token_(std::move(token))
    {
        if (limits_.ttl <= Clock::duration::zero() || !storeFactory_ || !clock_ || !token_) {
            throw std::invalid_argument("Invalid demo session registry configuration");
        }
    }

    // Capacity is a hard limit: never evict an active visitor to admit another.
    // Expired sessions are removed first; the caller should return HTTP 503
    // (or a friendly unavailable page) if this returns nullopt.
    std::optional<StartedSession> start() {
        const auto now = clock_();
        std::lock_guard lock(mutex_);
        expireLocked(now);
        if (sessions_.size() >= limits_.maxActiveSessions) {
            return std::nullopt;
        }

        // Handle the (astronomically unlikely) token collision without
        // overwriting another visitor's state. Also defend against a faulty
        // token source by bounding retries.
        for (int attempt = 0; attempt < 16; ++attempt) {
            auto token = token_();
            if (!validToken(token) || sessions_.contains(token)) {
                continue;
            }
            auto store = storeFactory_();
            if (!store) {
                throw std::runtime_error("Demo state factory returned null");
            }
            sessions_.emplace(token, Entry{store, now + limits_.ttl});
            return StartedSession{std::move(token), std::move(store)};
        }
        return std::nullopt;
    }

    // No session is ever created by GET or an unknown/forged cookie.
    std::shared_ptr<Store> find(std::string_view token) {
        if (!validToken(token)) {
            return nullptr;
        }
        const auto now = clock_();
        std::lock_guard lock(mutex_);
        const auto it = sessions_.find(std::string(token));
        if (it == sessions_.end()) {
            return nullptr;
        }
        if (now >= it->second.expiresAt) {
            sessions_.erase(it);
            return nullptr;
        }
        return it->second.store;
    }

    // Replace only this visitor's state. The bearer token remains the same;
    // reset does NOT extend its fixed lifetime. Existing in-flight calls may
    // finish against their old store, but cannot mutate the new store.
    bool reset(std::string_view token) {
        if (!validToken(token)) {
            return false;
        }
        const auto now = clock_();
        std::lock_guard lock(mutex_);
        const auto it = sessions_.find(std::string(token));
        if (it == sessions_.end()) {
            return false;
        }
        if (now >= it->second.expiresAt) {
            sessions_.erase(it);
            return false;
        }
        auto fresh = storeFactory_();
        if (!fresh) {
            throw std::runtime_error("Demo state factory returned null");
        }
        it->second.store = std::move(fresh);
        return true;
    }

    bool close(std::string_view token) {
        if (!validToken(token)) {
            return false;
        }
        std::lock_guard lock(mutex_);
        return sessions_.erase(std::string(token)) != 0;
    }

    std::size_t cleanup() {
        std::lock_guard lock(mutex_);
        const auto oldSize = sessions_.size();
        expireLocked(clock_());
        return oldSize - sessions_.size();
    }

    std::size_t activeCount() {
        std::lock_guard lock(mutex_);
        expireLocked(clock_());
        return sessions_.size();
    }

    static bool validToken(std::string_view token) {
        // Strict parser, rejects arbitrary user input and unbounded cookies.
        if (token.size() != 64) {
            return false;
        }
        return std::all_of(token.begin(), token.end(), [](const char ch) {
            return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
        });
    }

private:
    struct Entry {
        std::shared_ptr<Store> store;
        TimePoint expiresAt;
    };

    void expireLocked(TimePoint now) {
        for (auto it = sessions_.begin(); it != sessions_.end();) {
            if (now >= it->second.expiresAt) {
                it = sessions_.erase(it);
            } else {
                ++it;
            }
        }
    }

    Limits limits_;
    StoreFactory storeFactory_;
    ClockFunction clock_;
    TokenFunction token_;
    std::mutex mutex_;
    std::unordered_map<std::string, Entry> sessions_;
};

} // namespace website::demo_runtime
