#include "ui/ReportView.h"
#include "service/FinanceService.h"
#include "service/ReportService.h"
#include "service/StatisticService.h"
#include "ui/Display.h"
#include "ui/Format.h"
#include <iomanip>
#include <iostream>

static void printAmountLine(const std::string& label, const Currency& value,
                            ColorRole role = ColorRole::Title) {
    Display::notice(Format::padRight(label, 22) + Format::colorize(Format::money(value), role));
}

static void printTotals(const ReportService::Totals& t) {
    printAmountLine("Total Income", t.income, ColorRole::Income);
    printAmountLine("Total Expense", t.expense, ColorRole::Expense);
    printAmountLine("Net Balance", t.net(), (t.net() < Currency(0)) ? ColorRole::Expense : ColorRole::Accent);
}

static void printComparisonBlock(const std::string& label,
                                 const StatisticService::AmountComparison& c) {
    Display::section(label);
    printAmountLine("Selected month", c.current);
    printAmountLine("Previous month", c.previous);
    printAmountLine("Difference", c.difference);
    if (!c.hasPercentChange) {
        Display::notice("Percent change        N/A (previous month is 0)");
    } else {
        std::cout << "  Percent change        " << std::fixed << std::setprecision(2)
                  << c.percentChange << "%\n" << std::defaultfloat;
    }
}

// Read one or multiple years for Annual Statistics (Spec Section 4).
static InputStatus readYearList(DynamicArray<int>& years) {
    int count = 0;
    InputStatus s = Input::readInt("How many years to analyze (1-10)", 1, 10, count);
    if (s != InputStatus::Ok) return s;

    for (int i = 0; i < count; ++i) {
        int y = 0;
        s = Input::readInt("Year #" + std::to_string(i + 1), Date::MIN_YEAR, Date::MAX_YEAR, y);
        if (s != InputStatus::Ok) return s;
        years.push_back(y);
    }
    return InputStatus::Ok;
}

namespace ReportView {

InputStatus show() {
    Display::title("Reports & Statistics");
    Display::notice("1. Time & Wallet-based Statistics (date range + per-wallet breakdown)");
    Display::notice("2. Annual Overview & Breakdown (one or multiple years)");
    Display::notice("3. Monthly Wallet Statistics (opening/closing balance)");
    Display::notice("4. Compare Month with Previous Month");
    Display::notice("0. Back");

    int choice = 0;
    InputStatus s = Input::readInt("Select report (0-4)", 0, 4, choice);
    if (s != InputStatus::Ok || choice == 0) return s;

    const Date today = Date::today();

    if (choice == 1) {
        Date from, to;
        int walletId = NULL_ID;
        s = Input::readDate("From date", false, Date(1, today.month(), today.year()), Date(), from);
        if (s != InputStatus::Ok) return s;
        s = Input::readDate("To date", false, (today < from) ? from : today, from, to);
        if (s != InputStatus::Ok) return s;
        s = Input::chooseWallet("Wallet filter", true, walletId);
        if (s != InputStatus::Ok) return s;

        ReportService::DateRangeReport r = ReportService::buildDateRangeReport(from, to, walletId);
        Display::section("DATE RANGE SUMMARY (" + from.toPaddedString() + " to " + to.toPaddedString() + ")");
        printTotals(r.total);
        Display::notice("Matched transactions  " + std::to_string(r.matchCount));

        // Break down detailed figures by separate wallets (required by Spec Section 4).
        Display::section("BREAKDOWN BY WALLET");
        for (int i = 0; i < Data::wallet.size(); ++i) {
            const IdData<Wallet>& w = Data::wallet.atIndex(static_cast<size_t>(i));
            if (walletId != NULL_ID && w.Id() != walletId) continue;
            const ReportService::Totals& wt = r.byWallet[static_cast<size_t>(i)];
            std::cout << "  " << Format::padRight(Format::truncate(w.Data.Name(), 18), 20)
                      << "In: " << Format::padRight(Format::money(wt.income), 18)
                      << "Out: " << Format::padRight(Format::money(wt.expense), 18)
                      << "Net: " << Format::money(wt.net()) << '\n';
        }
    } else if (choice == 2) {
        DynamicArray<int> years;
        s = readYearList(years);
        if (s != InputStatus::Ok) return s;

        ReportService::AnnualReport r = ReportService::buildAnnualReport(years);
        Display::section("ANNUAL OVERVIEW BY YEAR");
        for (size_t i = 0; i < r.byYear.size(); ++i) {
            const ReportService::YearSummary& ys = r.byYear[i];
            std::cout << "  " << ys.year << "   "
                      << "In: " << Format::padRight(Format::money(ys.totals.income), 18)
                      << "Out: " << Format::padRight(Format::money(ys.totals.expense), 18)
                      << "Net: " << Format::money(ys.totals.net()) << '\n';
        }
        Display::section("COMBINED TOTAL (SELECTED YEARS)");
        printTotals(r.total);

        Display::section("ANNUAL INCOME BREAKDOWN BY SOURCE");
        for (size_t i = 0; i < r.bySource.size(); ++i) {
            printAmountLine(r.bySource[i].name, r.bySource[i].amount);
        }

        Display::section("ANNUAL EXPENSE BREAKDOWN BY CATEGORY");
        for (size_t i = 0; i < r.byCategory.size(); ++i) {
            printAmountLine(r.byCategory[i].name, r.byCategory[i].amount);
        }
    } else {
        Date defaultMonth(1, today.month(), today.year());
        if (choice == 3 && defaultMonth > Date()) {
            defaultMonth = StatisticService::previousMonthStart(today);
        }
        Date picked;
        int walletId = NULL_ID;
        s = Input::readDate("Any date in report month", false, defaultMonth, Date(), picked);
        if (s != InputStatus::Ok) return s;
        s = Input::chooseWallet("Wallet filter", true, walletId);
        if (s != InputStatus::Ok) return s;

        if (choice == 3) {
            StatisticService::MonthlyWalletReport r =
                StatisticService::buildMonthlyReport(picked.month(), picked.year(), walletId);
            Display::section("MONTHLY WALLET STATISTICS");
            Display::notice(r.from.toPaddedString() + " to " + r.to.toPaddedString());
            printAmountLine("Opening balance", r.openingBalance);
            printAmountLine("Income", r.income);
            printAmountLine("Expense", r.expense);
            printAmountLine("Closing balance", r.closingBalance);
        } else {
            StatisticService::MonthlyComparison r =
                StatisticService::compareWithPreviousMonth(picked.month(), picked.year(), walletId);
            Display::section("MONTH COMPARISON (" + std::to_string(r.month) + "/"
                             + std::to_string(r.year) + " vs " + std::to_string(r.previousMonth)
                             + "/" + std::to_string(r.previousYear) + ")");
            printComparisonBlock("Income", r.income);
            printComparisonBlock("Expense", r.expense);
            Display::section("Net Balance");
            printAmountLine("Current net", r.currentNet);
            printAmountLine("Previous net", r.previousNet);
            Display::notice(Format::padRight("Net difference", 22) + Format::moneyRaw(r.netDifference));
        }
    }

    return Input::pause();
}

} // namespace ReportView