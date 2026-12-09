#include "service/StatisticService.h"

static bool isValidMonthYear(int month, int year) {
    return year >= Date::MIN_YEAR && year <= Date::MAX_YEAR && month >= 1 && month <= 12;
}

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
    if (!isValidMonthYear(month, year)) return false;
    if (limit.raw() <= 0 || (categoryId != NULL_ID && !Data::expenseCategory.hasEntry(categoryId)))
        return false;

    const Date start(1, month, year);
    const SpendingBudget budget{start, categoryId, limit};
    for (int i = 0; i < Data::spendingBudget.size(); ++i) {
        const IdData<SpendingBudget>& entry = Data::spendingBudget.atIndex(static_cast<size_t>(i));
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
    for (int i = 0; i < Data::expense.size(); ++i) {
        const Expense& tx = Data::expense.atIndex(static_cast<size_t>(i)).Data;
        if (tx.TransDate() >= from && tx.TransDate() <= to
            && (budget.categoryId == NULL_ID || tx.SourceId() == budget.categoryId)) {
            result.spent += tx.Amount();
        }
    }
    result.remaining = result.limit - result.spent;
    result.daysRemaining = (today > to) ? 0 : (to - ((today < from) ? from : today) + 1);
    if (result.daysRemaining > 0 && result.remaining.raw() > 0) {
        result.dailyAllowance = Currency(result.remaining.raw() / result.daysRemaining);
    }
    return result;
}

Date previousMonthStart(const Date& today) {
    if (today.year() == Date::MIN_YEAR && today.month() == 1) {
        return Date();
    }
    int prevMonth = (today.month() == 1) ? 12 : (today.month() - 1);
    int prevYear = (today.month() == 1) ? (today.year() - 1) : today.year();
    return Date(1, prevMonth, prevYear);
}

bool buildMonthlyReport(int month, int year, MonthlyWalletReport& out, int walletFilterId) {
    if (!isValidMonthYear(month, year)) return false;
    if (walletFilterId != NULL_ID && !Data::wallet.hasEntry(walletFilterId)) return false;

    const Date from(1, month, year);
    const Date to(Date::monthLen(month, year), month, year);

    ReportService::DateRangeReport flow;
    if (!ReportService::buildDateRangeReport(from, to, flow, walletFilterId)) return false;

    MonthlyWalletReport result;
    result.from = from;
    result.to = to;
    result.walletFilterId = walletFilterId;
    if (from > Date()) {
        ReportService::DateRangeReport before;
        if (!ReportService::buildDateRangeReport(Date(), from - 1, before, walletFilterId))
            return false;
        result.openingBalance = before.total.net();
    }
    result.income = flow.total.income;
    result.expense = flow.total.expense;

    ReportService::DateRangeReport throughEnd;
    if (!ReportService::buildDateRangeReport(Date(), to, throughEnd, walletFilterId))
        return false;
    result.closingBalance = throughEnd.total.net();

    out = result;
    return true;
}

bool compareWithPreviousMonth(int month, int year, MonthlyComparison& out, int walletFilterId) {
    if (!isValidMonthYear(month, year)) return false;
    if (month == 1 && year == Date::MIN_YEAR) return false;
    if (walletFilterId != NULL_ID && !Data::wallet.hasEntry(walletFilterId)) return false;

    int prevMonth = (month == 1) ? 12 : (month - 1);
    int prevYear = (month == 1) ? (year - 1) : year;

    const Date currentFrom(1, month, year);
    const Date currentTo(Date::monthLen(month, year), month, year);
    const Date prevFrom(1, prevMonth, prevYear);
    const Date prevTo(Date::monthLen(prevMonth, prevYear), prevMonth, prevYear);

    ReportService::DateRangeReport cur;
    ReportService::DateRangeReport prev;
    if (!ReportService::buildDateRangeReport(currentFrom, currentTo, cur, walletFilterId))
        return false;
    if (!ReportService::buildDateRangeReport(prevFrom, prevTo, prev, walletFilterId))
        return false;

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

    out = result;
    return true;
}

} // namespace StatisticService
