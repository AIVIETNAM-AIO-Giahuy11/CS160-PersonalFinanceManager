#include "include\data\data.h"
#include <fstream>
#include <stdexcept>
#include <filesystem>

// Header (File magic + version)
namespace {
    constexpr uint32_t FILE_MAGIC = 0x50464D31; // "PFM1"
    constexpr uint32_t FILE_VERSION = 1;
}

namespace Data {
    void serializeData() {
        const std::string tempPath = SAVE_PATH + ".tmp";
        std::ofstream out(tempPath, std::ios::binary);
        if (!out.is_open()) 
            throw std::runtime_error("Cannot open save file for writing");
        
        BinaryIO::Write<uint32_t>(out, FILE_MAGIC);
        BinaryIO::Write<uint32_t>(out, FILE_VERSION);

        wallet.write(out);
        incomeSource.write(out);
        expenseCategory.write(out);
        income.write(out);
        expense.write(out);
        recurringIncome.write(out);
        recurringExpense.write(out);

        out.flush();
        if (!out) 
            throw std::runtime_error("Cannot save data");
        out.close();

        std::filesystem::rename(tempPath, SAVE_PATH);
    }

    void deserializeData() {
        if (!std::filesystem::exists(SAVE_PATH)) return; //First time launching, no data
        std::ifstream in(SAVE_PATH, std::ios::binary);
        if (!in.is_open())
            throw std::runtime_error("Cannot open save file for reading");
        if (BinaryIO::Read<uint32_t>(in) != FILE_MAGIC ||
            BinaryIO::Read<uint32_t>(in) != FILE_VERSION) 
            throw std::runtime_error("Cannot recognize file format");

        DataContainer<Wallet> tempWallet;
        DataContainer<IncomeSource> tempIncomeSource;
        DataContainer<ExpenseCategory> tempExpenseCategory;
        DataContainer<Income> tempIncome;
        DataContainer<Expense> tempExpense;
        DataContainer<RecurringIncome> tempRecurringIncome;
        DataContainer<RecurringExpense> tempRecurringExpense;

        tempWallet.read(in);
        tempIncomeSource.read(in);
        tempExpenseCategory.read(in);
        tempIncome.read(in);
        tempExpense.read(in);
        tempRecurringIncome.read(in);
        tempRecurringExpense.read(in);
        
        if (!in) 
            throw std::runtime_error("Cannot read data");
        wallet = tempWallet;
        incomeSource = tempIncomeSource;
        expenseCategory = tempExpenseCategory;
        income = tempIncome;
        expense = tempExpense;
        recurringIncome = tempRecurringIncome;
        recurringExpense = tempRecurringExpense;
        
        in.close();
    }

    void saveIfAuto() {
        if (autoSave)
            serializeData();
    }
}
