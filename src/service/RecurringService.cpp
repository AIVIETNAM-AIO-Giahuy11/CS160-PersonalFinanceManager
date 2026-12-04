#include "service/RecurringService.h"
#include "service/FinanceService.h"
#include "stat/handler.h"

static bool isValidRuleCommon(const _recurring_transaction_base& rule) {
    int freqCode = static_cast<int>(rule.Freq());
    return rule.Amount() > Currency(0)
        && rule.DateEnd() >= rule.DateStr()
        && FinanceService::isValidDescription(rule.Desc())
        && freqCode >= 0 && freqCode <= 3
        && Data::wallet.hasEntry(rule.WalletId());
}

// Check whether rule `ruleId` has already generated a transaction on `due`.
static bool alreadyPostedIncome(int ruleId, const Date& due) {
    for (int i = 0; i < Data::income.size(); ++i) {
        const Income& tx = Data::income.atIndex(static_cast<size_t>(i)).Data;
        if (tx.RuleId() == ruleId && tx.TransDate() == due) return true;
    }
    return false;
}

static bool alreadyPostedExpense(int ruleId, const Date& due) {
    for (int i = 0; i < Data::expense.size(); ++i) {
        const Expense& tx = Data::expense.atIndex(static_cast<size_t>(i)).Data;
        if (tx.RuleId() == ruleId && tx.TransDate() == due) return true;
    }
    return false;
}

namespace RecurringService {

std::string frequencyName(Frequency frequency) {
    switch (frequency) {
    case Frequency::DAILY:   return "Daily";
    case Frequency::WEEKLY:  return "Weekly";
    case Frequency::MONTHLY: return "Monthly";
    case Frequency::YEARLY:  return "Yearly";
    }
    return "Unknown";
}

bool addRecurringIncome(const RecurringIncome& rule) {
    if (Data::recurringIncome.size() + Data::recurringExpense.size() >= FinanceService::RULE_LIMIT)
        return false;
    if (!isValidRuleCommon(rule) || !Data::incomeSource.hasEntry(rule.SourceId()))
        return false;
    Data::recurringIncome.addEntry(rule);
    return true;
}

bool addRecurringExpense(const RecurringExpense& rule) {
    if (Data::recurringIncome.size() + Data::recurringExpense.size() >= FinanceService::RULE_LIMIT)
        return false;
    if (!isValidRuleCommon(rule) || !Data::expenseCategory.hasEntry(rule.SourceId()))
        return false;
    Data::recurringExpense.addEntry(rule);
    return true;
}

bool deleteRecurringIncome(int id) {
    if (!Data::recurringIncome.hasEntry(id)) return false;
    Data::recurringIncome.eraseEntry(id);
    return true;
}

bool deleteRecurringExpense(int id) {
    if (!Data::recurringExpense.hasEntry(id)) return false;
    Data::recurringExpense.eraseEntry(id);
    return true;
}

int syncForCurrentMonth(const Date& today) {
    int existingCount = Data::income.size() + Data::expense.size();
    if (existingCount > FinanceService::TRANSACTION_LIMIT) return -1;

    DynamicArray<Income> pendingIncomes;
    DynamicArray<Expense> pendingExpenses;
    long long addedIncome = 0;
    long long addedExpense = 0;

    // Check every day in the current month up to `today` so missed days still post once.
    for (int day = 1; day <= today.day(); ++day) {
        Date due(day, today.month(), today.year());

        for (int i = 0; i < Data::recurringIncome.size(); ++i) {
            const IdData<RecurringIncome>& entry = Data::recurringIncome.atIndex(static_cast<size_t>(i));
            const RecurringIncome& rule = entry.Data;
            if (Stat::evaluateRecurringTransaction(rule, due, due) == Currency(0)) continue;
            if (alreadyPostedIncome(entry.Id(), due)) continue;

            int totalAfter = existingCount + static_cast<int>(pendingIncomes.size() + pendingExpenses.size());
            if (totalAfter >= FinanceService::TRANSACTION_LIMIT) return -1;
            long long amt = rule.Amount().raw();
            if (addedIncome > FinanceService::MAX_TOTAL_VND - amt) return -1; // Overflow guard

            addedIncome += amt;
            pendingIncomes.push_back(
                Income(due, rule.Amount(), rule.SourceId(), rule.WalletId(), rule.Desc(), entry.Id()));
        }

        for (int i = 0; i < Data::recurringExpense.size(); ++i) {
            const IdData<RecurringExpense>& entry = Data::recurringExpense.atIndex(static_cast<size_t>(i));
            const RecurringExpense& rule = entry.Data;
            if (Stat::evaluateRecurringTransaction(rule, due, due) == Currency(0)) continue;
            if (alreadyPostedExpense(entry.Id(), due)) continue;

            int totalAfter = existingCount + static_cast<int>(pendingIncomes.size() + pendingExpenses.size());
            if (totalAfter >= FinanceService::TRANSACTION_LIMIT) return -1;
            long long amt = rule.Amount().raw();
            if (addedExpense > FinanceService::MAX_TOTAL_VND - amt) return -1; // Overflow guard

            addedExpense += amt;
            pendingExpenses.push_back(
                Expense(due, rule.Amount(), rule.SourceId(), rule.WalletId(), rule.Desc(), entry.Id()));
        }
    }

    if (pendingIncomes.empty() && pendingExpenses.empty()) return 0;
    if (!FinanceService::canAddAmounts(Currency(addedIncome), Currency(addedExpense))) return -1;

    // Stage into temporary copies before committing (all-or-nothing, Topic 8).
    DataContainer<Income> nextIncomes = Data::income;
    DataContainer<Expense> nextExpenses = Data::expense;
    for (size_t i = 0; i < pendingIncomes.size(); ++i) nextIncomes.addEntry(pendingIncomes[i]);
    for (size_t i = 0; i < pendingExpenses.size(); ++i) nextExpenses.addEntry(pendingExpenses[i]);
    Data::income.swapWith(nextIncomes);
    Data::expense.swapWith(nextExpenses);
    return static_cast<int>(pendingIncomes.size() + pendingExpenses.size());
}

} // namespace RecurringService