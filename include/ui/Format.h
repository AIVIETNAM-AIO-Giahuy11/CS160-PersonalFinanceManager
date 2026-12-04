// include/ui/Format.h
#pragma once
#include "core/Currency.h"
#include <string>

// Semantic color roles instead of raw ANSI escape codes in UI views (Topic 2).
enum class ColorRole {
    Title,
    Accent,
    Income,
    Expense,
    Muted
};

namespace Format {

// Wrap `text` with ANSI color codes when Terminal::hasColor() is true.
std::string colorize(const std::string& text, ColorRole role);

std::string padRight(const std::string& text, int width);
std::string truncate(const std::string& text, int maxWidth);
std::string money(const Currency& amount, bool showPlus = false);
std::string moneyRaw(long long amount, bool showPlus = false);

} // namespace Format