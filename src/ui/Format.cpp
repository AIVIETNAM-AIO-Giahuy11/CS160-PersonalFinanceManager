// src/ui/Format.cpp
#include "ui/Format.h"
#include "ui/Terminal.h"
#include <climits>

// Standard 16-color ANSI codes (simple, portable across Windows, macOS, and Linux).
static const char* ansiCode(ColorRole role) {
    switch (role) {
    case ColorRole::Title:   return "\x1b[1;37m"; // Bold white
    case ColorRole::Accent:  return "\x1b[1;36m"; // Bold cyan
    case ColorRole::Income:  return "\x1b[32m";   // Green
    case ColorRole::Expense: return "\x1b[31m";   // Red
    case ColorRole::Muted:   return "\x1b[90m";   // Gray
    }
    return "";
}

namespace Format {

std::string colorize(const std::string& text, ColorRole role) {
    if (!Terminal::hasColor()) return text;
    return std::string(ansiCode(role)) + text + "\x1b[0m";
}

std::string padRight(const std::string& text, int width) {
    int missing = width - static_cast<int>(text.size());
    if (missing <= 0) return text;
    return text + std::string(static_cast<size_t>(missing), ' ');
}

std::string truncate(const std::string& text, int maxWidth) {
    if (maxWidth <= 0) return "";
    if (static_cast<int>(text.size()) <= maxWidth) return text;
    if (maxWidth <= 3) return std::string(static_cast<size_t>(maxWidth), '.');
    return text.substr(0, static_cast<size_t>(maxWidth - 3)) + "...";
}

std::string money(const Currency& amount, bool showPlus) {
    return moneyRaw(amount.raw(), showPlus);
}

std::string moneyRaw(long long raw, bool showPlus) {
    bool negative = raw < 0;
    // Convert via unsigned to avoid signed overflow UB if raw == LLONG_MIN (Topic 1).
    unsigned long long mag = negative
        ? (0ULL - static_cast<unsigned long long>(raw))
        : static_cast<unsigned long long>(raw);

    std::string digits = std::to_string(mag);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) {
        digits.insert(static_cast<size_t>(i), ".");
    }
    std::string prefix = negative ? "-" : ((showPlus && raw > 0) ? "+" : "");
    return prefix + digits + " VND";
}

} // namespace Format