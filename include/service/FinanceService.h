#pragma once
#include "core/Currency.h"
#include "core/Date.h"
#include "core/DynamicArray.h"
#include "data/data.h"
#include <string>

namespace FinanceService {

// Shared validation bounds (all signed int to avoid signed/unsigned comparisons).
constexpr int NAME_LIMIT = 80;
constexpr int DESCRIPTION_LIMIT = 240;
constexpr int ITEM_LIMIT = 10000;
constexpr int TRANSACTION_LIMIT = 1000000;
constexpr int RULE_LIMIT = 10000;
constexpr long long MAX_TOTAL_VND = 10'000'000'000'000'000LL;

// Text validation helpers.
std::string trimText(const std::string& text);
bool isPrintable(const std::string& text);
bool isValidDescription(const std::string& text);

// Reference-integrity checks before deleting master data.
bool isWalletInUse(int id);
bool isIncomeSourceInUse(int id);
bool isExpenseCategoryInUse(int id);

// Overflow guard before committing new income/expense amounts.
bool canAddAmounts(const Currency& income, const Currency& expense);

// Flat view of an Income or Expense record for UI display.
struct TransactionItem {
    int id = NULL_ID;
    bool isIncome = true;
    Date date;
    Currency amount;
    int sourceId = NULL_ID;
    int walletId = NULL_ID;
    std::string description;
    int ruleId = NULL_ID;
};

struct DashboardSummary {
    Currency totalBalance;
    Currency monthIncome;
    Currency monthExpense;
    DynamicArray<Currency> walletBalances;
    DynamicArray<TransactionItem> recent;
};

void seedDefaultMasterData();

// Master data CRUD.
bool addWallet(const std::string& name);
bool renameWallet(int id, const std::string& name);
bool deleteWallet(int id);

bool addIncomeSource(const std::string& name);
bool renameIncomeSource(int id, const std::string& name);
bool deleteIncomeSource(int id);

bool addExpenseCategory(const std::string& name);
bool renameExpenseCategory(int id, const std::string& name);
bool deleteExpenseCategory(int id);

// Safe ID-to-name lookup (never throws if an ID is missing).
std::string walletName(int id);
std::string incomeSourceName(int id);
std::string expenseCategoryName(int id);

// Transaction CRUD.
bool addIncome(const Income& tx);
bool addExpense(const Expense& tx);
bool updateIncome(int id, const Income& tx);
bool updateExpense(int id, const Expense& tx);
bool deleteIncome(int id);
bool deleteExpense(int id);

// Aggregated views.
DashboardSummary getDashboardSummary(const Date& today);
DynamicArray<TransactionItem> getAllTransactionsSorted();

} // namespace FinanceService