#include "support/website_test_support.hpp"

#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace {

struct Response {
    int status = 0;
    std::string headers;
    std::string body;
};

// Standalone client: the Website helper only supports GET without cookies.
Response request(unsigned short port, std::string_view verb, std::string_view path,
                 std::string_view cookie = {}, std::string_view origin = {},
                 std::string_view form = {}) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        throw std::runtime_error("socket");
    }

    struct CloseFd {
        int fd;
        ~CloseFd() {
            if (fd >= 0) {
                ::close(fd);
            }
        }
    }

    closer{fd};
    timeval timeout{};
    timeout.tv_sec = 2;
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        throw std::runtime_error("connect");
    }

    std::string text = std::string(verb) + " " + std::string(path) +
        " HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n";
    if (!cookie.empty()) {
        text += "Cookie: " + std::string(cookie) + "\r\n";
    }
    if (!origin.empty()) {
        text += "Origin: " + std::string(origin) + "\r\n";
    }
    if (verb == "POST") {
        text += "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: " +
            std::to_string(form.size()) + "\r\n";
    }
    text += "\r\n";
    text += form;
    std::size_t offset = 0;
    while (offset < text.size()) {
#ifdef MSG_NOSIGNAL
        constexpr int sendFlags = MSG_NOSIGNAL;
#else
        constexpr int sendFlags = 0;
#endif
        const auto sent = ::send(fd, text.data()+offset, text.size()-offset, sendFlags);
        if (sent <= 0) {
            throw std::runtime_error("send");
        }
        offset += static_cast<std::size_t>(sent);
    }
    std::string bytes;
    char buffer[8192];
    ssize_t received = 0;
    while ((received = ::recv(fd, buffer, sizeof(buffer), 0)) > 0) {
        bytes.append(buffer, static_cast<std::size_t>(received));
        if (bytes.size() > 2 * 1024 * 1024) {
            throw std::runtime_error("large response");
        }
    }
    if (bytes.find("\r\n\r\n") == std::string::npos) {
        throw std::runtime_error("incomplete HTTP response");
    }

    Response response;
    std::istringstream first(bytes.substr(0, bytes.find("\r\n")));
    std::string version;
    first >> version >> response.status;
    const auto bodyAt = bytes.find("\r\n\r\n");
    response.headers = bytes.substr(0, bodyAt);
    response.body = bytes.substr(bodyAt+4);
    return response;
}

std::string sessionCookie(const Response& response) {
    const auto key = response.headers.find("dg_demo_sid=");
    if (key == std::string::npos) {
        return {};
    }
    const auto end = response.headers.find(';', key);
    const auto line = response.headers.find("\r\n", key);
    return response.headers.substr(key, std::min(end, line) - key);
}

class DemoServer {
public:
    explicit DemoServer(unsigned short port): port_(port) {
        child_ = ::fork();
        if (child_ < 0) {
            throw std::runtime_error("fork");
        }
        if (child_ == 0) {
            ::setenv("MINISTORE_DEMO_ENV", "development", 1);
            const auto portText = std::to_string(port_);
            ::setenv("MINISTORE_DEMO_PORT", portText.c_str(), 1);
            const auto origin = std::string("http://localhost:") + portText;
            ::setenv("MINISTORE_DEMO_PUBLIC_ORIGIN", origin.c_str(), 1);
            ::chdir(WEBSITE_TEST_SOURCE_ROOT);
            ::execl(MINI_STORE_DEMO_TEST_BINARY, MINI_STORE_DEMO_TEST_BINARY, nullptr);
            ::_exit(127);
        }
        for (int i = 0; i < 80; ++i) {
            int status = 0;
            if (::waitpid(child_, &status, WNOHANG) == child_) {
                child_ = -1;
                throw std::runtime_error("demo server exited early");
            }
            try {
                if (request(port_, "GET", "/demo").status == 200) {
                    return;
                }
            } catch (const std::exception&) {}
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        throw std::runtime_error("demo server startup timed out");
    }

    ~DemoServer() {
        if (child_ <= 0) {
            return;
        }
        ::kill(child_, SIGTERM);
        for (int i = 0; i < 20; ++i) {
            int status = 0;
            if (::waitpid(child_, &status, WNOHANG) == child_) {
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        ::kill(child_, SIGKILL);
        ::waitpid(child_, nullptr, 0);
    }

    DemoServer(const DemoServer&) = delete;
    DemoServer& operator=(const DemoServer&) = delete;

private:
    unsigned short port_;
    pid_t child_ = -1;
};

TEST(MiniStoreDemoHttpTests, TwoVisitorsHaveIsolatedOrdersCartsAndReset) {
    const auto port = website::test::availableLoopbackPort();
    DemoServer server(port);
    const auto origin = "http://localhost:" + std::to_string(port);
    for (std::string_view healthPath : {"/health/live", "/health/ready"}) {
        EXPECT_EQ(request(port, "GET", healthPath).status, 200) << healthPath;
    }
    // The proxy must not blanket-block /__drogular/: these are public
    // framework-owned assets used by the Demo's UI and Interactions runtime.
    EXPECT_EQ(request(port, "GET", "/__drogular/assets/interactions.js").status, 200);
    EXPECT_EQ(request(port, "GET", "/__drogular/assets/ui.css").status, 200);
    const auto welcome = request(port, "GET", "/demo");
    EXPECT_EQ(welcome.status, 200);
    EXPECT_NE(welcome.body.find("Start my demo"), std::string::npos);
    EXPECT_NE(welcome.body.find("Mini Store"), std::string::npos);
    const auto anonymous = request(port, "GET", "/staff/orders");
    EXPECT_EQ(anonymous.status, 200);
    EXPECT_NE(anonymous.body.find("Start my demo"), std::string::npos);
    EXPECT_EQ(request(port, "GET", "/fragments/staff/orders").status, 401);
    EXPECT_EQ(request(port, "POST", "/demo/start", {}, "https://evil.example.org").status, 403);

    const auto aStart = request(port, "POST", "/demo/start", {}, origin);
    const auto bStart = request(port, "POST", "/demo/start", {}, origin);
    ASSERT_EQ(aStart.status, 302);
    ASSERT_EQ(bStart.status, 302);
    const auto a = sessionCookie(aStart);
    const auto b = sessionCookie(bStart);
    ASSERT_FALSE(a.empty());
    ASSERT_FALSE(b.empty());
    EXPECT_NE(a, b);
    EXPECT_NE(aStart.headers.find("HttpOnly"), std::string::npos);
    EXPECT_NE(aStart.headers.find("SameSite=Strict"), std::string::npos);

    // Controls are at the top of BOTH full-page layouts, not appended below
    // the main content or injected into a fragment-replacement container.
    const auto storefront = request(port, "GET", "/", a);
    ASSERT_EQ(storefront.status, 200);
    const auto toolbar = storefront.body.find("class=\"demo-toolbar\"");
    const auto topbar = storefront.body.find("mini-store-topbar");
    ASSERT_NE(toolbar, std::string::npos);
    ASSERT_NE(topbar, std::string::npos);
    EXPECT_LT(toolbar, topbar);
    EXPECT_NE(storefront.body.find("Reset Demo"), std::string::npos);
    EXPECT_NE(storefront.body.find("Confirm reset"), std::string::npos);
    EXPECT_NE(storefront.body.find("End Session"), std::string::npos);
    EXPECT_NE(storefront.body.find("<details"), std::string::npos);
    EXPECT_NE(storefront.body.find("action=\"/demo/reset\""), std::string::npos);
    EXPECT_NE(storefront.body.find("action=\"/demo/end\""), std::string::npos);
    EXPECT_NE(storefront.body.find("/assets/demo-controls.css"), std::string::npos);

    const auto staff = request(port, "GET", "/staff/orders", a);
    ASSERT_EQ(staff.status, 200);
    const auto staffToolbar = staff.body.find("class=\"demo-toolbar\"");
    const auto staffShell = staff.body.find("mini-store-staff-shell");
    ASSERT_NE(staffToolbar, std::string::npos);
    ASSERT_NE(staffShell, std::string::npos);
    EXPECT_LT(staffToolbar, staffShell);
    EXPECT_NE(staff.body.find("Reset Demo"), std::string::npos);
    EXPECT_NE(staff.body.find("End Session"), std::string::npos);
    const auto stylesheet = request(port, "GET", "/assets/demo-controls.css");
    ASSERT_EQ(stylesheet.status, 200);
    EXPECT_NE(stylesheet.body.find(".demo-toolbar-confirm"), std::string::npos);
    // Mini Store's language cookie is independent of the demo session token.
    const auto german = request(port, "GET", "/", a + "; lang=de");
    ASSERT_EQ(german.status, 200);
    EXPECT_NE(german.body.find("Demo zurücksetzen"), std::string::npos);
    EXPECT_NE(german.body.find("Sitzung beenden"), std::string::npos);

    ASSERT_EQ(request(port, "GET", "/staff/orders", a).status, 200);
    ASSERT_EQ(request(port, "GET", "/staff/orders", b).status, 200);
    EXPECT_EQ(request(port, "POST", "/cart/add", a, "https://evil.example.org",
                      "productId=1&quantity=1").status, 403);
    const auto aAdd = request(port, "POST", "/cart/add", a, origin,
                              "productId=1&quantity=1&returnUrl=%2Fcart");
    ASSERT_EQ(aAdd.status, 302);
    EXPECT_NE(request(port, "GET", "/cart", a).body.find("cart"), std::string::npos);
    EXPECT_NE(request(port, "GET", "/cart", a).body.find("mini-store-cart-row"), std::string::npos);
    EXPECT_EQ(request(port, "GET", "/cart", b).body.find("mini-store-cart-row"), std::string::npos);
    const auto aOrder = request(port, "POST", "/checkout/place", a, origin,
                                "name=AliceDemo&email=alice%40example.test");
    ASSERT_EQ(aOrder.status, 302);
    const auto ordersA = request(port, "GET", "/staff/orders", a);
    const auto ordersB = request(port, "GET", "/staff/orders", b);
    EXPECT_NE(ordersA.body.find("AliceDemo"), std::string::npos);
    EXPECT_EQ(ordersB.body.find("AliceDemo"), std::string::npos);
    ASSERT_EQ(request(port, "POST", "/cart/add", b, origin,
                      "productId=1&quantity=1&returnUrl=%2Fcart").status, 302);
    EXPECT_NE(request(port, "GET", "/cart", b).body.find("mini-store-cart-row"), std::string::npos);
    EXPECT_EQ(request(port, "GET", "/cart", a).body.find("mini-store-cart-row"), std::string::npos);
    ASSERT_EQ(request(port, "POST", "/demo/reset", a, origin).status, 302);
    EXPECT_EQ(request(port, "GET", "/staff/orders", a).body.find("AliceDemo"), std::string::npos);
    EXPECT_EQ(request(port, "GET", "/staff/orders", b).body.find("AliceDemo"), std::string::npos);
    ASSERT_EQ(request(port, "POST", "/demo/reset", b, origin).status, 302);
    EXPECT_EQ(request(port, "GET", "/cart", b).body.find("mini-store-cart-row"), std::string::npos);
    EXPECT_EQ(request(port, "POST", "/demo/end", a, origin).status, 302);
    EXPECT_NE(request(port, "GET", "/staff/orders", a).body.find("Start my demo"), std::string::npos);
    EXPECT_EQ(request(port, "GET", "/staff/orders", b).status, 200);
}

} // namespace
