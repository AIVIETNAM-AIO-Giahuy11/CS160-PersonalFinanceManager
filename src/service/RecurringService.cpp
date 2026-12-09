#include "service/RecurringService.h"
#include "service/FinanceService.h"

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

// Collect all due dates of `rule` in [rule.DateStr(), min(today, rule.DateEnd())].
static void collectDueDates(const _recurring_transaction_base& rule,
                            const Date& today,
                            DynamicArray<Date>& outDates) {
    Date start = rule.DateStr();
    Date limit = (rule.DateEnd() < today) ? rule.DateEnd() : today;
    if (start > limit) return;

    if (rule.Freq() == Frequency::DAILY) {
        Date due = start;
        while (true) {
            outDates.push_back(due);
            if (due >= limit) break;
            due += 1;
        }
    } else if (rule.Freq() == Frequency::WEEKLY) {
        Date due = start;
        while (true) {
            outDates.push_back(due);
            if (limit - due < 7) break;
            due += 7;
        }
    } else if (rule.Freq() == Frequency::MONTHLY) {
        int year = start.year();
        int month = start.month();
        while (true) {
            int maxDay = Date::monthLen(month, year);
            int day = (start.day() < maxDay) ? start.day() : maxDay;
            Date due(day, month, year);
            if (due > limit) break;
            outDates.push_back(due);
            ++month;
            if (month > 12) {
                month = 1;
                ++year;
                if (year > limit.year()) break;
            }
        }
    } else if (rule.Freq() == Frequency::YEARLY) {
        int year = start.year();
        while (year <= limit.year()) {
            int maxDay = Date::monthLen(start.month(), year);
            int day = (start.day() < maxDay) ? start.day() : maxDay;
            Date due(day, start.month(), year);
            if (due > limit) break;
            outDates.push_back(due);
            ++year;
        }
    }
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

    // 1. Sync all due recurring incomes from start date up to `today` without duplicates.
    for (int i = 0; i < Data::recurringIncome.size(); ++i) {
        const IdData<RecurringIncome>& entry = Data::recurringIncome.atIndex(static_cast<size_t>(i));
        const RecurringIncome& rule = entry.Data;
        DynamicArray<Date> dueDates;
        collectDueDates(rule, today, dueDates);

        for (size_t k = 0; k < dueDates.size(); ++k) {
            const Date& due = dueDates[k];
            if (alreadyPostedIncome(entry.Id(), due)) continue;

            int totalAfter = existingCount + static_cast<int>(pendingIncomes.size() + pendingExpenses.size());
            if (totalAfter >= FinanceService::TRANSACTION_LIMIT) return -1;
            long long amt = rule.Amount().raw();
            if (addedIncome > FinanceService::MAX_TOTAL_VND - amt) return -1;

            addedIncome += amt;
            pendingIncomes.push_back(
                Income(due, rule.Amount(), rule.SourceId(), rule.WalletId(), rule.Desc(), entry.Id()));
        }
    }

    // 2. Sync all due recurring expenses from start date up to `today` without duplicates.
    for (int i = 0; i < Data::recurringExpense.size(); ++i) {
        const IdData<RecurringExpense>& entry = Data::recurringExpense.atIndex(static_cast<size_t>(i));
        const RecurringExpense& rule = entry.Data;
        DynamicArray<Date> dueDates;
        collectDueDates(rule, today, dueDates);

        for (size_t k = 0; k < dueDates.size(); ++k) {
            const Date& due = dueDates[k];
            if (alreadyPostedExpense(entry.Id(), due)) continue;

            int totalAfter = existingCount + static_cast<int>(pendingIncomes.size() + pendingExpenses.size());
            if (totalAfter >= FinanceService::TRANSACTION_LIMIT) return -1;
            long long amt = rule.Amount().raw();
            if (addedExpense > FinanceService::MAX_TOTAL_VND - amt) return -1;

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