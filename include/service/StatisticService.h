#pragma once
#include "service/ReportService.h"

namespace StatisticService {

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
MonthlyWalletReport buildMonthlyReport(int month, int year, int walletFilterId = NULL_ID);
MonthlyComparison compareWithPreviousMonth(int month, int year, int walletFilterId = NULL_ID);

} // namespace StatisticService