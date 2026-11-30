#pragma once

#include "demo_runtime/demo_store_access.hpp"
#include "demo_runtime/mini_store_demo_security.hpp"

#include <drogular/action_handler.hpp>
#include <drogular/action_result.hpp>
#include <drogular/app.hpp>
#include <drogular/page.hpp>

#include <drogon/HttpRequest.h>
#include <drogon/HttpTypes.h>

#include <memory>
#include <string>

namespace website::demo_runtime {

inline bool postOriginAllowed(drogular::ActionContext& context) {
    const auto config = context.requireService<DemoSecurityConfig>();
    const auto request = context.request();
    return request && sameOriginPost(request->getHeader("Origin"), config->publicOrigin);
}

inline drogular::ActionResult forbidden() {
    return drogular::ActionResult::html("Forbidden", drogon::k403Forbidden);
}

inline drogular::ActionResult sessionRequired() {
    return drogular::ActionResult::html("Demo session expired. Open /demo to start again.",
                                        drogon::k401Unauthorized);
}

inline drogular::CookieOptions sessionCookieOptions(bool production, int maxAge) {
    drogular::CookieOptions options;
    options.path = "/";
    options.httpOnly = true;
    options.secure = production;
    options.sameSite = drogular::CookieSameSite::Strict;
    options.maxAge = maxAge;
    return options;
}

// Public landing route; no state is ever created by GET.
class DemoWelcomePage final : public drogular::TemplatePage {
public:
    std::string templatePath() const override { return "demo_welcome.html"; }
};

template<class UpstreamPage>
class DemoProtectedPage final : public drogular::TemplatePage {
public:
    void onInit(drogular::RenderContext& context) override {
        admitted_ = static_cast<bool>(demoState(context));
        if (admitted_) {
            UpstreamPage page;
            page.onInit(context);
        }
    }

    std::string templatePath() const override {
        return admitted_ ? UpstreamPage{}.templatePath() : "demo_welcome.html";
    }

    std::string layoutPath() const override {
        return admitted_ ? UpstreamPage{}.layoutPath() : "";
    }

private:
    bool admitted_ = false;
};

template<class UpstreamAction>
class DemoProtectedGet final : public drogular::ActionHandler {
public:
    drogular::ActionResult handle(drogular::ActionContext& context) override {
        if (!demoState(context)) {
            return sessionRequired();
        }
        UpstreamAction action;
        return action.handle(context);
    }
};

template<class UpstreamAction>
class DemoProtectedPost final : public drogular::ActionHandler {
public:
    drogular::ActionResult handle(drogular::ActionContext& context) override {
        if (!postOriginAllowed(context)) {
            return forbidden();
        }
        if (!demoState(context)) {
            return sessionRequired();
        }
        UpstreamAction action;
        return action.handle(context);
    }
};

class DemoStartAction final : public drogular::ActionHandler {
public:
    drogular::ActionResult handle(drogular::ActionContext& context) override {
        if (!postOriginAllowed(context)) {
            return forbidden();
        }
        const auto existing = demoState(context);
        if (existing) {
            return drogular::ActionResult::redirect("/");
        }
        const auto sessions = context.requireService<MiniStoreDemoSessions>();
        const auto started = sessions->start();
        if (!started) {
            return drogular::ActionResult::html(
                "Demo is busy. Please try again later.", drogon::k503ServiceUnavailable);
        }
        const auto config = context.requireService<DemoSecurityConfig>();
        return drogular::ActionResult::redirect("/").cookie(
            std::string(demoSessionCookie), started->token,
            sessionCookieOptions(config->production, config->sessionMaxAge));
    }
};

class DemoResetAction final : public drogular::ActionHandler {
public:
    drogular::ActionResult handle(drogular::ActionContext& context) override {
        if (!postOriginAllowed(context)) {
            return forbidden();
        }
        const auto token = context.cookie(std::string(demoSessionCookie));
        const auto sessions = context.requireService<MiniStoreDemoSessions>();
        if (!token || !sessions->reset(*token)) {
            return sessionRequired();
        }
        return drogular::ActionResult::redirect("/");
    }
};

class DemoEndAction final : public drogular::ActionHandler {
public:
    drogular::ActionResult handle(drogular::ActionContext& context) override {
        if (!postOriginAllowed(context)) {
            return forbidden();
        }
        const auto token = context.cookie(std::string(demoSessionCookie));
        const auto sessions = context.requireService<MiniStoreDemoSessions>();
        if (token) {
            (void)sessions->close(*token);
        }
        const auto config = context.requireService<DemoSecurityConfig>();
        return drogular::ActionResult::redirect("/demo").cookie(
            std::string(demoSessionCookie), "", sessionCookieOptions(config->production, 0));
    }
};

} // namespace website::demo_runtime
