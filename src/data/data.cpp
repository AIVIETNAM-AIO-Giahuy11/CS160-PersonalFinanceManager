#include "include\data\data.h"
#include <fstream>
#include <stdexcept>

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
            throw std::runtime_error("Cannot flush save file");
        out.close();
    }

    void deserializeData() {
        std::ifstream in(SAVE_PATH, std::ios::binary);
        if (!in.is_open())
            throw std::runtime_error("Cannot open save file for reading");

        wallet.read(in);
        incomeSource.read(in);
        expenseCategory.read(in);
        income.read(in);
        expense.read(in);
        recurringIncome.read(in);
        recurringExpense.read(in);
    }

    void saveIfAuto() {
        if (autoSave)
            serializeData();
    }
}
