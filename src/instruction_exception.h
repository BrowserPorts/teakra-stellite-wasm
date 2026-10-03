#pragma once
// SPDX-License-Identifier: MIT

#include <stdexcept>

namespace Teakra {

class UnimplementedException : public std::runtime_error {
public:
    UnimplementedException() : std::runtime_error("unimplemented") {}
};

[[noreturn]] void ThrowUnimplemented();

} // namespace Teakra
