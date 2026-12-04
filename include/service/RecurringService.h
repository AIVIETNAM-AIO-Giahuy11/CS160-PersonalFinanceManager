#pragma once
#include "core/Date.h"
#include "data/data.h"
#include <string>

namespace RecurringService {

std::string frequencyName(Frequency frequency);

// Manage recurring income/expense rules.
bool addRecurringIncome(const RecurringIncome& rule);
bool addRecurringExpense(const RecurringExpense& rule);
bool deleteRecurringIncome(int id);
bool deleteRecurringExpense(int id);

// Auto-post due recurring transactions for the current month without duplicates.
// Returns the number of newly posted transactions, or -1 if limits/overflow prevent posting.
int syncForCurrentMonth(const Date& today);

} // namespace RecurringService