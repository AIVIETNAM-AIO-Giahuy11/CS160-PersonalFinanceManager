#include "service/ReportService.h"
#include <stdexcept>

// Linear lookup by ID on small master lists (Topic 4, avoids repeating binary search 3 times).
static int findWalletIndex(int id) {
    for (int i = 0; i < Data::wallet.size(); ++i)
        if (Data::wallet.atIndex(static_cast<size_t>(i)).Id() == id) return i;
    return -1;
}

static int findBreakdownIndex(const DynamicArray<ReportService::BreakdownItem>& list, int id) {
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].id == id) return static_cast<int>(i);
    return -1;
}

// Binary search on sorted years using overflow-safe midpoint (Topic 4).
static int findYearIndex(const DynamicArray<ReportService::YearSummary>& list, int year) {
    int lo = 0, hi = static_cast<int>(list.size());
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        int cur = list[static_cast<size_t>(mid)].year;
        if (cur < year) lo = mid + 1;
        else if (cur > year) hi = mid;
        else return mid;
    }
    return -1;
}

// Sort and deduplicate selected years using insertion sort (Topic 3 & Topic 4).
static DynamicArray<int> sortUniqueYears(const DynamicArray<int>& rawYears) {
    DynamicArray<int> sorted = rawYears;
    for (size_t i = 1; i < sorted.size(); ++i) {
        int key = sorted[i];
        size_t j = i;
        while (j > 0 && sorted[j - 1] > key) {
            sorted[j] = sorted[j - 1];
            --j;
        }
        sorted[j] = key;
    }
    DynamicArray<int> unique;
    for (size_t i = 0; i < sorted.size(); ++i) {
        if (unique.empty() || unique.back() != sorted[i]) unique.push_back(sorted[i]);
    }
    return unique;
}

namespace ReportService {

DateRangeReport buildDateRangeReport(const Date& from, const Date& to, int walletFilterId) {
    if (to < from) throw std::invalid_argument("End date must be on or after start date.");
    if (walletFilterId != NULL_ID && !Data::wallet.hasEntry(walletFilterId))
        throw std::invalid_argument("Wallet does not exist.");

    DateRangeReport report;
    report.from = from;
    report.to = to;
    report.walletFilterId = walletFilterId;
    report.byWallet.resize(static_cast<size_t>(Data::wallet.size()), Totals{});

    for (int i = 0; i < Data::income.size(); ++i) {
        const Income& tx = Data::income.atIndex(static_cast<size_t>(i)).Data;
        if (tx.TransDate() < from || tx.TransDate() > to) continue;
        if (walletFilterId != NULL_ID && tx.WalletId() != walletFilterId) continue;

        ++report.matchCount;
        report.total.income += tx.Amount();
        int idx = findWalletIndex(tx.WalletId());
        if (idx >= 0) report.byWallet[static_cast<size_t>(idx)].income += tx.Amount();
    }

    for (int i = 0; i < Data::expense.size(); ++i) {
        const Expense& tx = Data::expense.atIndex(static_cast<size_t>(i)).Data;
        if (tx.TransDate() < from || tx.TransDate() > to) continue;
        if (walletFilterId != NULL_ID && tx.WalletId() != walletFilterId) continue;

        ++report.matchCount;
        report.total.expense += tx.Amount();
        int idx = findWalletIndex(tx.WalletId());
        if (idx >= 0) report.byWallet[static_cast<size_t>(idx)].expense += tx.Amount();
    }

    return report;
}

AnnualReport buildAnnualReport(const DynamicArray<int>& rawYears) {
    AnnualReport report;
    DynamicArray<int> years = sortUniqueYears(rawYears);

    for (size_t i = 0; i < years.size(); ++i) {
        if (years[i] < Date::MIN_YEAR || years[i] > Date::MAX_YEAR)
            throw std::invalid_argument("Year is outside supported range.");
        report.byYear.push_back(YearSummary{years[i], Totals{}});
    }
    for (int i = 0; i < Data::incomeSource.size(); ++i) {
        const IdData<IncomeSource>& e = Data::incomeSource.atIndex(static_cast<size_t>(i));
        report.bySource.push_back(BreakdownItem{e.Id(), e.Data.Name(), Currency(0)});
    }
    for (int i = 0; i < Data::expenseCategory.size(); ++i) {
        const IdData<ExpenseCategory>& e = Data::expenseCategory.atIndex(static_cast<size_t>(i));
        report.byCategory.push_back(BreakdownItem{e.Id(), e.Data.Name(), Currency(0)});
    }

    for (int i = 0; i < Data::income.size(); ++i) {
        const Income& tx = Data::income.atIndex(static_cast<size_t>(i)).Data;
        int yIdx = findYearIndex(report.byYear, tx.TransDate().year());
        if (yIdx < 0) continue;

        report.total.income += tx.Amount();
        report.byYear[static_cast<size_t>(yIdx)].totals.income += tx.Amount();
        int sIdx = findBreakdownIndex(report.bySource, tx.SourceId());
        if (sIdx >= 0) report.bySource[static_cast<size_t>(sIdx)].amount += tx.Amount();
    }

    for (int i = 0; i < Data::expense.size(); ++i) {
        const Expense& tx = Data::expense.atIndex(static_cast<size_t>(i)).Data;
        int yIdx = findYearIndex(report.byYear, tx.TransDate().year());
        if (yIdx < 0) continue;

        report.total.expense += tx.Amount();
        report.byYear[static_cast<size_t>(yIdx)].totals.expense += tx.Amount();
        int cIdx = findBreakdownIndex(report.byCategory, tx.SourceId());
        if (cIdx >= 0) report.byCategory[static_cast<size_t>(cIdx)].amount += tx.Amount();
    }

    return report;
}

} // namespace ReportService