#include "service/FinanceService.h"
#include "service/ReportService.h"
#include "manager/WalletManager.h"
#include "manager/IncomeSourceManager.h"
#include "manager/ExpenseCategoryManager.h"
#include <cctype>

// Convert ASCII letters to lowercase for case-insensitive duplicate checks.
static std::string toLowerKey(const std::string& name) {
    std::string key = FinanceService::trimText(name);
    for (size_t i = 0; i < key.size(); ++i) {
        key[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(key[i])));
    }
    return key;
}

static bool validName(const std::string& name) {
    int len = static_cast<int>(name.size());
    return len > 0 && len <= FinanceService::NAME_LIMIT && FinanceService::isPrintable(name);
}

static bool walletTaken(const std::string& key, int exceptId) {
    for (int i = 0; i < Data::wallet.size(); ++i) {
        const IdData<Wallet>& e = Data::wallet.atIndex(static_cast<size_t>(i));
        if (e.Id() != exceptId && toLowerKey(e.Data.Name()) == key) return true;
    }
    return false;
}

static bool sourceTaken(const std::string& key, int exceptId) {
    for (int i = 0; i < Data::incomeSource.size(); ++i) {
        const IdData<IncomeSource>& e = Data::incomeSource.atIndex(static_cast<size_t>(i));
        if (e.Id() != exceptId && toLowerKey(e.Data.Name()) == key) return true;
    }
    return false;
}

static bool categoryTaken(const std::string& key, int exceptId) {
    for (int i = 0; i < Data::expenseCategory.size(); ++i) {
        const IdData<ExpenseCategory>& e = Data::expenseCategory.atIndex(static_cast<size_t>(i));
        if (e.Id() != exceptId && toLowerKey(e.Data.Name()) == key) return true;
    }
    return false;
}

// Precondition overflow guard BEFORE adding (Topic 1): checks sum + extra <= MAX_TOTAL_VND.
static bool fitsTotal(bool isIncome, int exceptId, long long extra) {
    long long total = 0;
    int count = isIncome ? Data::income.size() : Data::expense.size();
    for (int i = 0; i < count; ++i) {
        int id = isIncome ? Data::income.atIndex(static_cast<size_t>(i)).Id()
                          : Data::expense.atIndex(static_cast<size_t>(i)).Id();
        if (id == exceptId) continue;
        long long val = isIncome ? Data::income.atIndex(static_cast<size_t>(i)).Data.Amount().raw()
                                 : Data::expense.atIndex(static_cast<size_t>(i)).Data.Amount().raw();
        if (total > FinanceService::MAX_TOTAL_VND - val) return false;
        total += val;
    }
    return extra <= FinanceService::MAX_TOTAL_VND - total;
}

// Common validation shared by Income and Expense.
static bool validTxCommon(const _transaction_base& tx) {
    return tx.Amount() > Currency(0)
        && tx.RuleId() >= NULL_ID
        && FinanceService::isValidDescription(tx.Desc())
        && Data::wallet.hasEntry(tx.WalletId());
}

static bool isNewer(const FinanceService::TransactionItem& a,
                    const FinanceService::TransactionItem& b) {
    if (a.date != b.date) return a.date > b.date;
    if (a.id != b.id) return a.id > b.id;
    return a.isIncome && !b.isIncome;
}

namespace FinanceService {

std::string trimText(const std::string& text) {
    int first = 0;
    int last = static_cast<int>(text.size()) - 1;
    while (first <= last && std::isspace(static_cast<unsigned char>(text[first]))) ++first;
    while (last >= first && std::isspace(static_cast<unsigned char>(text[last]))) --last;
    if (first > last) return "";
    return text.substr(static_cast<size_t>(first), static_cast<size_t>(last - first + 1));
}

bool isPrintable(const std::string& text) {
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 32 || c > 126) return false; // Printable ASCII only
    }
    return true;
}

bool isValidDescription(const std::string& text) {
    return static_cast<int>(text.size()) <= DESCRIPTION_LIMIT && isPrintable(text);
}

void seedDefaultMasterData() {
    if (Data::wallet.empty()) { addWallet("Cash"); addWallet("Bank Account"); }
    if (Data::incomeSource.empty()) { addIncomeSource("Salary"); addIncomeSource("Bonus"); }
    if (Data::expenseCategory.empty()) {
        addExpenseCategory("Food & Dining"); addExpenseCategory("Transport"); addExpenseCategory("Housing");
    }
}

bool addWallet(const std::string& name) {
    std::string clean = trimText(name);
    if (Data::wallet.size() >= ITEM_LIMIT || !validName(clean) || walletTaken(toLowerKey(clean), NULL_ID))
        return false;
    return WalletManager::addWallet(clean);
}

bool renameWallet(int id, const std::string& name) {
    std::string clean = trimText(name);
    if (!validName(clean) || walletTaken(toLowerKey(clean), id)) return false;
    return WalletManager::renameWallet(id, clean);
}

bool deleteWallet(int id) { return WalletManager::deleteWallet(id); }

bool addIncomeSource(const std::string& name) {
    std::string clean = trimText(name);
    if (Data::incomeSource.size() >= ITEM_LIMIT || !validName(clean) || sourceTaken(toLowerKey(clean), NULL_ID))
        return false;
    return IncomeSourceManager::addIncomeSource(clean);
}

bool renameIncomeSource(int id, const std::string& name) {
    std::string clean = trimText(name);
    if (!validName(clean) || sourceTaken(toLowerKey(clean), id)) return false;
    return IncomeSourceManager::renameIncomeSource(id, clean);
}

bool deleteIncomeSource(int id) { return IncomeSourceManager::deleteIncomeSource(id); }

bool addExpenseCategory(const std::string& name) {
    std::string clean = trimText(name);
    if (Data::expenseCategory.size() >= ITEM_LIMIT || !validName(clean) || categoryTaken(toLowerKey(clean), NULL_ID))
        return false;
    return ExpenseCategoryManager::addExpenseCategory(clean);
}

bool renameExpenseCategory(int id, const std::string& name) {
    std::string clean = trimText(name);
    if (!validName(clean) || categoryTaken(toLowerKey(clean), id)) return false;
    return ExpenseCategoryManager::renameExpenseCategory(id, clean);
}

bool deleteExpenseCategory(int id) { return ExpenseCategoryManager::deleteExpenseCategory(id); }

bool isWalletInUse(int id) {
    for (int i = 0; i < Data::income.size(); ++i)
        if (Data::income.atIndex(static_cast<size_t>(i)).Data.WalletId() == id) return true;
    for (int i = 0; i < Data::expense.size(); ++i)
        if (Data::expense.atIndex(static_cast<size_t>(i)).Data.WalletId() == id) return true;
    for (int i = 0; i < Data::recurringIncome.size(); ++i)
        if (Data::recurringIncome.atIndex(static_cast<size_t>(i)).Data.WalletId() == id) return true;
    for (int i = 0; i < Data::recurringExpense.size(); ++i)
        if (Data::recurringExpense.atIndex(static_cast<size_t>(i)).Data.WalletId() == id) return true;
    return false;
}

bool isIncomeSourceInUse(int id) { return IncomeSourceManager::isIncomeSourceInUse(id); }
bool isExpenseCategoryInUse(int id) { return ExpenseCategoryManager::isExpenseCategoryInUse(id); }

std::string walletName(int id) {
    return Data::wallet.hasEntry(id) ? Data::wallet.getEntry(id).Name() : "[missing wallet]";
}
std::string incomeSourceName(int id) {
    return Data::incomeSource.hasEntry(id) ? Data::incomeSource.getEntry(id).Name() : "[missing source]";
}
std::string expenseCategoryName(int id) {
    return Data::expenseCategory.hasEntry(id) ? Data::expenseCategory.getEntry(id).Name() : "[missing category]";
}

bool canAddAmounts(const Currency& income, const Currency& expense) {
    return fitsTotal(true, NULL_ID, income.raw()) && fitsTotal(false, NULL_ID, expense.raw());
}

bool addIncome(const Income& tx) {
    if (Data::income.size() + Data::expense.size() >= TRANSACTION_LIMIT) return false;
    if (!validTxCommon(tx) || !Data::incomeSource.hasEntry(tx.SourceId())) return false;
    if (!fitsTotal(true, NULL_ID, tx.Amount().raw())) return false;
    Data::income.addEntry(tx);
    return true;
}

bool addExpense(const Expense& tx) {
    if (Data::income.size() + Data::expense.size() >= TRANSACTION_LIMIT) return false;
    if (!validTxCommon(tx) || !Data::expenseCategory.hasEntry(tx.SourceId())) return false;
    if (!fitsTotal(false, NULL_ID, tx.Amount().raw())) return false;
    Data::expense.addEntry(tx);
    return true;
}

bool updateIncome(int id, const Income& tx) {
    if (!Data::income.hasEntry(id) || !validTxCommon(tx) || !Data::incomeSource.hasEntry(tx.SourceId()))
        return false;
    if (!fitsTotal(true, id, tx.Amount().raw())) return false;
    Data::income.writeEntry(id, tx);
    return true;
}

bool updateExpense(int id, const Expense& tx) {
    if (!Data::expense.hasEntry(id) || !validTxCommon(tx) || !Data::expenseCategory.hasEntry(tx.SourceId()))
        return false;
    if (!fitsTotal(false, id, tx.Amount().raw())) return false;
    Data::expense.writeEntry(id, tx);
    return true;
}

bool deleteIncome(int id) {
    if (!Data::income.hasEntry(id)) return false;
    Data::income.eraseEntry(id);
    return true;
}

bool deleteExpense(int id) {
    if (!Data::expense.hasEntry(id)) return false;
    Data::expense.eraseEntry(id);
    return true;
}

DynamicArray<TransactionItem> getAllTransactionsSorted() {
    DynamicArray<TransactionItem> result;
    for (int i = 0; i < Data::income.size(); ++i) {
        const IdData<Income>& e = Data::income.atIndex(static_cast<size_t>(i));
        result.push_back({e.Id(), true, e.Data.TransDate(), e.Data.Amount(),
                          e.Data.SourceId(), e.Data.WalletId(), e.Data.Desc(), e.Data.RuleId()});
    }
    for (int i = 0; i < Data::expense.size(); ++i) {
        const IdData<Expense>& e = Data::expense.atIndex(static_cast<size_t>(i));
        result.push_back({e.Id(), false, e.Data.TransDate(), e.Data.Amount(),
                          e.Data.SourceId(), e.Data.WalletId(), e.Data.Desc(), e.Data.RuleId()});
    }

    // Insertion sort (newest first). Invariant: result[0..i-1] is sorted.
    for (size_t i = 1; i < result.size(); ++i) {
        TransactionItem key = result[i];
        size_t j = i;
        while (j > 0 && isNewer(key, result[j - 1])) {
            result[j] = result[j - 1];
            --j;
        }
        result[j] = key;
    }
    return result;
}

DashboardSummary getDashboardSummary(const Date& today) {
    DashboardSummary result;
    ReportService::DateRangeReport all = ReportService::buildDateRangeReport(Date(), today);
    ReportService::DateRangeReport month =
        ReportService::buildDateRangeReport(Date(1, today.month(), today.year()), today);

    result.totalBalance = all.total.net();
    result.monthIncome = month.total.income;
    result.monthExpense = month.total.expense;
    for (size_t i = 0; i < all.byWallet.size(); ++i) result.walletBalances.push_back(all.byWallet[i].net());

    DynamicArray<TransactionItem> txs = getAllTransactionsSorted();
    for (size_t i = 0; i < txs.size() && result.recent.size() < 2; ++i) {
        if (txs[i].date <= today) result.recent.push_back(txs[i]);
    }
    return result;
}

} // namespace FinanceService