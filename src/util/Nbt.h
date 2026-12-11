// SPDX-License-Identifier: LGPL-3.0-only
// Small read helpers for item user data (CompoundTag).
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/DoubleTag.h"
#include "mc/deps/nbt/FloatTag.h"
#include "mc/deps/nbt/Int64Tag.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/ListTag.h"
#include "mc/deps/nbt/ShortTag.h"
#include "mc/deps/nbt/StringTag.h"

namespace minihud::nbt {

inline std::optional<long long> num(CompoundTag const& tag, std::string_view key) {
    if (!tag.contains(key)) return std::nullopt;
    auto const& v = tag.at(key);
    switch (v.index()) {
    case Tag::Byte: return static_cast<long long>(v.get<ByteTag>().data);
    case Tag::Short: return static_cast<long long>(v.get<ShortTag>().data);
    case Tag::Int: return static_cast<long long>(v.get<IntTag>().data);
    case Tag::Int64: return static_cast<long long>(v.get<Int64Tag>().data);
    default: return std::nullopt;
    }
}

inline std::optional<std::string> str(CompoundTag const& tag, std::string_view key) {
    if (!tag.contains(key) || tag.at(key).index() != Tag::String) return std::nullopt;
    return std::string(static_cast<std::string const&>(tag.at(key).get<StringTag>()));
}

inline ListTag const* list(CompoundTag const& tag, std::string_view key) {
    if (!tag.contains(key) || tag.at(key).index() != Tag::List) return nullptr;
    return &tag.at(key).get<ListTag>();
}

inline CompoundTag const* compound(CompoundTag const& tag, std::string_view key) {
    if (!tag.contains(key) || tag.at(key).index() != Tag::Compound) return nullptr;
    return &tag.at(key).get<CompoundTag>();
}

// The first list called `key` in `tag` or in a nested compound (depth <= 3).
inline ListTag const* findList(CompoundTag const& tag, std::string_view key, int depth = 0) {
    if (auto const* l = list(tag, key)) return l;
    if (depth >= 3) return nullptr;
    for (auto const& [name, value] : tag) {
        (void)name;
        if (value.index() != Tag::Compound) continue;
        if (auto const* l = findList(value.get<CompoundTag>(), key, depth + 1)) return l;
    }
    return nullptr;
}

} // namespace minihud::nbt
