#pragma once
#include <charconv>
#include <optional>
#include <string_view>

// helper type for the visitor
template<class... Ts>
struct overloads : Ts... { using Ts::operator()...; };

template <typename T>
std::optional<T> parse_num(std::string_view s) {
    T val;
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), val);
    
    if (ec == std::errc{} && ptr == s.data() + s.size()) {
        return val;
    }
    
    return std::nullopt;
}

template<typename T, typename... Args>
std::optional<T> lift(std::optional<Args>... args) {
    if ((args.has_value() && ...))
        return T{ *args... };
    return std::nullopt;
}
