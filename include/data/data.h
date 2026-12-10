#pragma once
#include "core/DataContainer.h"
#include "domain/general.h"
#include "domain/SpendingBudget.h"
#include <string>

namespace Data
{
    enum class LoadStatus {
        Loaded,
        Missing,
        LoadError
    };

    inline DataContainer<Wallet> wallet;
    inline DataContainer<IncomeSource> incomeSource;
    inline DataContainer<ExpenseCategory> expenseCategory;
    inline DataContainer<Income> income;
    inline DataContainer<Expense> expense;
    inline DataContainer<RecurringIncome> recurringIncome;
    inline DataContainer<RecurringExpense> recurringExpense;
    inline DataContainer<SpendingBudget> spendingBudget;

    inline const std::string SAVE_PATH = "PFM.dat";
    inline bool autoSave = true;
    
    bool serializeData(const std::string& path, std::string& error);
    bool serializeData(std::string& error);

    LoadStatus deserializeData(const std::string& path, std::string& error);
    LoadStatus deserializeData(std::string& error);
    
    bool saveIfAuto(const std::string& path, std::string& error);
    bool saveIfAuto(std::string& error);
    
    inline void clearAll() {
        wallet.clear();
        incomeSource.clear();
        expenseCategory.clear();
        income.clear();
        expense.clear();
        recurringIncome.clear();
        recurringExpense.clear();
        spendingBudget.clear();
    }
}
