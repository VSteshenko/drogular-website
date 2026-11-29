#include "demo_runtime/secure_token.hpp"

#include <openssl/rand.h>

#include <array>
#include <stdexcept>

namespace website::demo_runtime {

std::string generateSecureToken() {
    std::array<unsigned char, 32> bytes{};
    if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1) {
        throw std::runtime_error("Unable to generate a secure demo session token");
    }

    constexpr char digits[] = "0123456789abcdef";
    std::string token;
    token.reserve(bytes.size() * 2);
    for (const auto byte : bytes) {
        token.push_back(digits[byte >> 4]);
        token.push_back(digits[byte & 0x0f]);
    }
    return token;
}

} // namespace website::demo_runtime
