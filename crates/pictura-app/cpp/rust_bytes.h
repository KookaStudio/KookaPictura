#pragma once

#include <QtCore/QByteArray>

#include <rust/cxx.h>

#include <cstddef>
#include <cstdint>

namespace pictura {

inline ::rust::Slice<const std::uint8_t> byteSlice(const QByteArray& bytes)
{
    return {reinterpret_cast<const std::uint8_t*>(bytes.constData()), std::size_t(bytes.size())};
}

inline ::rust::Vec<std::uint8_t> byteVec(const QByteArray& bytes)
{
    ::rust::Vec<std::uint8_t> out;
    out.reserve(std::size_t(bytes.size()));
    for (const char value : bytes) {
        out.push_back(std::uint8_t(value));
    }
    return out;
}

} // namespace pictura
