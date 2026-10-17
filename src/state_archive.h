// SPDX-License-Identifier: MIT
#pragma once

#include <array>
#include <atomic>
#include <bitset>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <vector>
#include <queue>
#include "common_types.h"

namespace Teakra {

// Snapshots contain fixed-width little-endian values, never host object layouts or callbacks.
class StateArchive {
public:
    explicit StateArchive(std::vector<u8>& output) : output(&output) {}
    explicit StateArchive(const std::vector<u8>& input) : input(&input) {}

    bool IsLoading() const {
        return input != nullptr;
    }

    template <typename... Values>
    void operator()(Values&... values) {
        (Value(values), ...);
    }

    void Bytes(u8* bytes, std::size_t count) {
        if (input) {
            if (count > input->size() - position)
                throw std::invalid_argument("Truncated DSP snapshot");
            std::memcpy(bytes, input->data() + position, count);
            position += count;
        } else {
            output->insert(output->end(), bytes, bytes + count);
        }
    }

    void Finish() const {
        if (input && position != input->size())
            throw std::invalid_argument("Trailing DSP snapshot data");
    }

private:
    template <typename T>
    void Value(T& value) {
        if constexpr (std::is_enum_v<T>) {
            auto raw = static_cast<std::underlying_type_t<T>>(value);
            Value(raw);
            if (input)
                value = static_cast<T>(raw);
        } else if constexpr (std::is_same_v<T, bool>) {
            u8 raw = value ? 1 : 0;
            Value(raw);
            if (raw > 1)
                throw std::invalid_argument("Invalid DSP snapshot boolean");
            if (input)
                value = raw != 0;
        } else if constexpr (std::is_integral_v<T>) {
            using Unsigned = std::make_unsigned_t<T>;
            std::array<u8, sizeof(T)> bytes{};
            if (!input) {
                auto raw = static_cast<Unsigned>(value);
                for (std::size_t i = 0; i < bytes.size(); ++i)
                    bytes[i] = static_cast<u8>(raw >> (i * 8));
            }
            Bytes(bytes.data(), bytes.size());
            if (input) {
                Unsigned raw = 0;
                for (std::size_t i = 0; i < bytes.size(); ++i)
                    raw |= static_cast<Unsigned>(bytes[i]) << (i * 8);
                value = static_cast<T>(raw);
            }
        } else {
            value.Serialize(*this);
        }
    }

    template <typename T, std::size_t Count>
    void Value(std::array<T, Count>& values) {
        for (auto& value : values)
            Value(value);
    }

    template <typename T>
    void Value(std::atomic<T>& value) {
        auto raw = value.load(std::memory_order_relaxed);
        Value(raw);
        if (input)
            value.store(raw, std::memory_order_relaxed);
    }

    template <std::size_t Count>
    void Value(std::bitset<Count>& value) {
        static_assert(Count <= 64);
        u64 raw = value.to_ullong();
        Value(raw);
        if constexpr (Count < 64) {
            if (raw >> Count)
                throw std::invalid_argument("Invalid DSP snapshot interrupt bits");
        }
        if (input)
            value = std::bitset<Count>{raw};
    }

    template <typename T>
    void Value(std::queue<T>& values) {
        u32 count = static_cast<u32>(values.size());
        Value(count);
        if (count > 64)
            throw std::invalid_argument("Invalid DSP snapshot FIFO length");
        if (input) {
            values = {};
            for (u32 i = 0; i < count; ++i) {
                T value{};
                Value(value);
                values.push(value);
            }
        } else {
            auto copy = values;
            while (!copy.empty()) {
                Value(copy.front());
                copy.pop();
            }
        }
    }

    std::vector<u8>* output = nullptr;
    const std::vector<u8>* input = nullptr;
    std::size_t position = 0;
};

} // namespace Teakra
