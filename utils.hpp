#pragma once
#include <charconv>
#include <optional>
#include <ostream>
#include <string_view>
#include <variant>

// helper type for the visitor
template<class... Ts>
struct overloads : Ts... { using Ts::operator()...; };

template<typename... Ts>
    requires (sizeof...(Ts) > 0)
std::ostream& operator<<(std::ostream& os, const std::variant<Ts...>& v) {
    std::visit([&os](const auto& val) { os << val; }, v);
    return os;
}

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

// Subtracts b from a, saturating at 0 rather than wrapping.
template<std::unsigned_integral T>
constexpr T saturating_sub(T a, T b) {
    return a > b ? a - b : T{0};
}
