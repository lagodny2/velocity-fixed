#pragma once
#include <utilities/logging/logging.hpp>
namespace features::misc::detail { void chat_print_velocity(const char*); }
namespace logging::chat {
inline void print(const char* text) { features::misc::detail::chat_print_velocity(text); }
inline void print_html(const char* text) { print(text); }
inline void print(const std::string& text) { print(text.c_str()); }
inline void print(std::string_view text) { print(std::string(text)); }
template<typename... Args> void print_fmt(std::string_view fmt, Args&&... args) {
 print(std::vformat(fmt, std::make_format_args(args...)));
}
}
