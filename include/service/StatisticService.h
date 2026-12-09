#pragma once
#include "service/ReportService.h"

namespace StatisticService {

constexpr int BUDGET_LIMIT = 10000;

struct BudgetReport {
    Currency limit;
    Currency spent;
    Currency remaining; // Negative when over budget.
    int daysRemaining = 0;
    Currency dailyAllowance; // Rounded down to whole VND; zero when exhausted.
};

// One budget per calendar month and category; NULL_ID covers all categories.
bool setBudget(int month, int year, int categoryId, const Currency& limit);
bool removeBudget(int id);
BudgetReport buildBudgetReport(const SpendingBudget& budget, const Date& today);

// Recorded cash flow for one calendar month; NULL_ID includes all wallets.
struct MonthlyWalletReport {
    Date from;
    Date to;
    int walletFilterId = NULL_ID;
    Currency openingBalance;
    Currency income;
    Currency expense;
    Currency closingBalance;
};

struct AmountComparison {
    Currency current;
    Currency previous;
    Currency difference;
    bool hasPercentChange = false; // False when previous month is 0 (avoid division by zero)
    double percentChange = 0.0;
};

struct MonthlyComparison {
    int month = 0;
    int year = 0;
    int previousMonth = 0;
    int previousYear = 0;
    int walletFilterId = NULL_ID;
    AmountComparison income;
    AmountComparison expense;
    Currency currentNet;
    Currency previousNet;
    long long netDifference = 0; // Stored in raw VND because difference can exceed Currency bounds
};

Date previousMonthStart(const Date& today);
bool buildMonthlyReport(int month, int year, MonthlyWalletReport& out,
                        int walletFilterId = NULL_ID);
bool compareWithPreviousMonth(int month, int year, MonthlyComparison& out,
                              int walletFilterId = NULL_ID);

} // namespace StatisticService
