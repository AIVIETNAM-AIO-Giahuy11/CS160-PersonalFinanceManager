// src/ui/DashboardView.cpp
#include "ui/DashboardView.h"
#include "core/Date.h"
#include "data/data.h"
#include "service/FinanceService.h"
#include "ui/Display.h"
#include "ui/Format.h"
#include "ui/Terminal.h"
#include <iostream>

static void printMenuItem(const std::string& num, const std::string& label) {
    std::cout << "  " << Format::colorize(num + ".", ColorRole::Accent) << " " << label << '\n';
}

namespace DashboardView {

InputStatus show(const std::string& message, int& outChoice) {
    const Date today = Date::today();
    const FinanceService::DashboardSummary sum = FinanceService::getDashboardSummary(today);

    Terminal::clear();
    std::cout << Format::colorize("  PERSONAL FINANCE MANAGER", ColorRole::Accent)
              << "   " << Format::colorize(today.toPaddedString(), ColorRole::Muted) << "\n\n";

    // Financial overview (Spec UI Requirement 1).
    ColorRole balColor = (sum.totalBalance < Currency(0)) ? ColorRole::Expense : ColorRole::Accent;
    std::string monthExpText = (sum.monthExpense > Currency(0))
        ? ("-" + Format::money(sum.monthExpense))
        : Format::money(sum.monthExpense);
    std::cout << "  Total Balance : " << Format::colorize(Format::money(sum.totalBalance), balColor) << '\n'
              << "  This Month    : " << Format::colorize(Format::money(sum.monthIncome, true), ColorRole::Income)
              << "  /  " << Format::colorize(monthExpText, ColorRole::Expense) << '\n';
    Display::section("WALLET BALANCES");
    if (Data::wallet.empty()) {
        Display::notice("No wallets yet.");
    } else {
        for (int i = 0; i < Data::wallet.size(); ++i) {
            const Currency& bal = sum.walletBalances[static_cast<size_t>(i)];
            std::string name = Format::padRight(
                Format::truncate(Data::wallet.atIndex(static_cast<size_t>(i)).Data.Name(), 22), 24);
            ColorRole role = (bal < Currency(0)) ? ColorRole::Expense : ColorRole::Title;
            std::cout << "  " << name << Format::colorize(Format::money(bal), role) << '\n';
        }
    }

    if (!message.empty()) {
        std::cout << '\n' << Format::colorize("  " + message, ColorRole::Accent) << '\n';
    }

    // Standard numbered menu (100% portable across Windows, macOS, and Linux).
    Display::section("MENU");
    printMenuItem("1", "Add Transaction");
    printMenuItem("2", "Transaction History");
    printMenuItem("3", "Recurring Rules");
    printMenuItem("4", "Wallets");
    printMenuItem("5", "Income Sources");
    printMenuItem("6", "Expense Categories");
    printMenuItem("7", "Reports & Statistics");
    printMenuItem("0", "Exit");
    std::cout << '\n';

    return Input::readInt("Select menu (0-7)", 0, 7, outChoice);
}

} // namespace DashboardView