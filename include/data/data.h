#pragma once
#include "core/DataContainer.h"
#include "domain/general.h"
#include <string>

namespace Data
{
    inline DataContainer<Wallet> wallet;
    inline DataContainer<IncomeSource> incomeSource;
    inline DataContainer<ExpenseCategory> expenseCategory;
    inline DataContainer<Income> income;
    inline DataContainer<Expense> expense;
    inline DataContainer<RecurringIncome> recurringIncome;
    inline DataContainer<RecurringExpense> recurringExpense;

    inline void clearAll() {
        wallet.clear();
        incomeSource.clear();
        expenseCategory.clear();
        income.clear();
        expense.clear();
        recurringIncome.clear();
        recurringExpense.clear();
    }

    inline const std::string SAVE_PATH = "PFM.dat";
    inline bool autoSave = true;

    void serializeData();
    void deserializeData();
    void saveIfAuto();
}