#pragma once

#include <string>

namespace website::demo_runtime {

// A cryptographically random 256-bit bearer token, hexadecimal-encoded.
// Throws on entropy failure; never use timestamps or std::mt19937 as a substitute.
std::string generateSecureToken();

} // namespace website::demo_runtime
