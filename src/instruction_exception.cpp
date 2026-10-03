// SPDX-License-Identifier: MIT

#include "instruction_exception.h"

namespace Teakra {

[[noreturn]] void ThrowUnimplemented() {
    throw UnimplementedException();
}

} // namespace Teakra
