// src/ui/Display.cpp
#include "ui/Display.h"
#include "ui/Format.h"
#include "ui/Terminal.h"
#include "ui/Sound.h"
#include "ui/miniaudio.h"
#include <iostream>

namespace Display {

void title(const std::string& name) {
    Terminal::clear();
    std::cout << '\n'
              << Format::colorize("  " + name, ColorRole::Title) << '\n'
              << Format::colorize("  (Type /cancel to return to dashboard)", ColorRole::Muted)
              << "\n\n";
}

void section(const std::string& name) {
    std::cout << '\n' << Format::colorize("  " + name, ColorRole::Accent) << '\n';
}

void notice(const std::string& msg) {
    std::cout << "  " << msg << '\n';
}

void problem(const std::string& msg) {
    Sound::playError();
    std::cout << Format::colorize("  [Error] " + msg, ColorRole::Expense) << '\n';
}

void walletList(const DataContainer<Wallet>& list) {
    if (list.empty()) { notice("No wallets yet."); return; }
    for (int i = 0; i < list.size(); ++i) {
        std::cout << "  " << Format::colorize(std::to_string(i + 1) + ".", ColorRole::Accent)
                  << " " << list.atIndex(static_cast<size_t>(i)).Data.Name() << '\n';
    }
}

void incomeSourceList(const DataContainer<IncomeSource>& list) {
    if (list.empty()) { notice("No income sources yet."); return; }
    for (int i = 0; i < list.size(); ++i) {
        std::cout << "  " << Format::colorize(std::to_string(i + 1) + ".", ColorRole::Accent)
                  << " " << list.atIndex(static_cast<size_t>(i)).Data.Name() << '\n';
    }
}

void expenseCategoryList(const DataContainer<ExpenseCategory>& list) {
    if (list.empty()) { notice("No expense categories yet."); return; }
    for (int i = 0; i < list.size(); ++i) {
        std::cout << "  " << Format::colorize(std::to_string(i + 1) + ".", ColorRole::Accent)
                  << " " << list.atIndex(static_cast<size_t>(i)).Data.Name() << '\n';
    }
}

} // namespace Display