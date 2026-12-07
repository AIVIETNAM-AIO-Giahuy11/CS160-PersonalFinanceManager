#include "service/StatisticService.h"
#include <stdexcept>

static StatisticService::AmountComparison compareAmounts(const Currency& current,
                                                         const Currency& previous) {
    StatisticService::AmountComparison result;
    result.current = current;
    result.previous = previous;
    result.difference = current - previous;

    // Guard against division by zero when previous month total is 0 (Topic 1 & Topic 2).
    if (previous.raw() != 0) {
        result.hasPercentChange = true;
        double diff = static_cast<double>(current.raw()) - static_cast<double>(previous.raw());
        result.percentChange = (diff / static_cast<double>(previous.raw())) * 100.0;
    }
    return result;
}

namespace StatisticService {

bool setBudget(int month, int year, int categoryId, const Currency& limit) {
    const Date start(1, month, year);
    if (limit.raw() <= 0 || (categoryId != NULL_ID && !Data::expenseCategory.hasEntry(categoryId)))
        return false;
    const SpendingBudget budget{start, categoryId, limit};
    for (const auto& entry : Data::spendingBudget) {
        if (entry.Data.month == start && entry.Data.categoryId == categoryId) {
            Data::spendingBudget.writeEntry(entry.Id(), budget);
            return true;
        }
    }
    if (Data::spendingBudget.size() >= BUDGET_LIMIT) return false;
    Data::spendingBudget.addEntry(budget);
    return true;
}

bool removeBudget(int id) {
    if (!Data::spendingBudget.hasEntry(id)) return false;
    Data::spendingBudget.eraseEntry(id);
    return true;
}

BudgetReport buildBudgetReport(const SpendingBudget& budget, const Date& today) {
    const Date from(1, budget.month.month(), budget.month.year());
    const Date to(Date::monthLen(from.month(), from.year()), from.month(), from.year());
    BudgetReport result;
    result.limit = budget.limit;
    // Include all recorded expenses in this month, including future-dated entries,
    // so already planned spending is reserved in the daily allowance.
    for (const auto& entry : Data::expense) {
        const auto& tx = entry.Data;
        if (tx.TransDate() >= from && tx.TransDate() <= to
            && (budget.categoryId == NULL_ID || tx.SourceId() == budget.categoryId))
            result.spent += tx.Amount();
    }
    result.remaining = result.limit - result.spent;
    result.daysRemaining = today > to ? 0 : to - (today < from ? from : today) + 1;
    if (result.daysRemaining > 0 && result.remaining.raw() > 0)
        result.dailyAllowance = Currency(result.remaining.raw() / result.daysRemaining);
    return result;
}

Date previousMonthStart(const Date& today) {
    Date lastDayPrevMonth = Date(1, today.month(), today.year()) - 1;
    return Date(1, lastDayPrevMonth.month(), lastDayPrevMonth.year());
}

MonthlyWalletReport buildMonthlyReport(int month, int year, int walletFilterId) {
    // Constructing `from` validates month and year before indexing monthLen.
    const Date from(1, month, year);
    const Date to(Date::monthLen(month, year), month, year);
    const ReportService::DateRangeReport flow =
        ReportService::buildDateRangeReport(from, to, walletFilterId);

    MonthlyWalletReport result;
    result.from = from;
    result.to = to;
    result.walletFilterId = walletFilterId;
    if (from > Date()) {
        result.openingBalance =
            ReportService::buildDateRangeReport(Date(), from - 1, walletFilterId).total.net();
    }
    result.income = flow.total.income;
    result.expense = flow.total.expense;
    result.closingBalance =
        ReportService::buildDateRangeReport(Date(), to, walletFilterId).total.net();
    return result;
}

MonthlyComparison compareWithPreviousMonth(int month, int year, int walletFilterId) {
    const Date currentFrom(1, month, year);
    if (month == 1 && year == Date::MIN_YEAR) {
        throw std::out_of_range("Previous month is outside supported date range.");
    }
    if (walletFilterId != NULL_ID && !Data::wallet.hasEntry(walletFilterId)) {
        throw std::invalid_argument("Wallet does not exist.");
    }

    int prevMonth = (month == 1) ? 12 : (month - 1);
    int prevYear = (month == 1) ? (year - 1) : year;

    const Date currentTo(Date::monthLen(month, year), month, year);
    const Date prevFrom(1, prevMonth, prevYear);
    const Date prevTo(Date::monthLen(prevMonth, prevYear), prevMonth, prevYear);

    const ReportService::DateRangeReport cur =
        ReportService::buildDateRangeReport(currentFrom, currentTo, walletFilterId);
    const ReportService::DateRangeReport prev =
        ReportService::buildDateRangeReport(prevFrom, prevTo, walletFilterId);

    MonthlyComparison result;
    result.month = month;
    result.year = year;
    result.previousMonth = prevMonth;
    result.previousYear = prevYear;
    result.walletFilterId = walletFilterId;
    result.income = compareAmounts(cur.total.income, prev.total.income);
    result.expense = compareAmounts(cur.total.expense, prev.total.expense);
    result.currentNet = cur.total.net();
    result.previousNet = prev.total.net();
    result.netDifference = result.currentNet.raw() - result.previousNet.raw();
    return result;
}

} // namespace StatisticService
