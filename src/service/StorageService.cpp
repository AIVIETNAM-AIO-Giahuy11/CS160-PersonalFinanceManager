#include "service/StorageService.h"
#include "data/data.h"
#include "service/FinanceService.h"
#include "service/StatisticService.h"
#include <climits>
#include <cstdint>
#include <cstdio>
#include <fstream>

// Portable binary encoding assumes 8-bit bytes (Topic 10).
static_assert(CHAR_BIT == 8, "Binary format requires 8-bit bytes.");

// File layout (all multi-byte integers are Little-Endian):
//   Header: magic "PFM!" (4 bytes) + version (1 byte)
//   Sections in order: wallets, incomeSources, expenseCategories,
//                      recurringIncomes, recurringExpenses, incomes, expenses,
//                      spendingBudgets (v3 only)
static const char MAGIC[4] = {'P', 'F', 'M', '!'};
static constexpr int FORMAT_VERSION = 3; // v2 files remain readable; v3 appends budgets.

struct Snapshot {
    DataContainer<Wallet> wallet;
    DataContainer<IncomeSource> incomeSource;
    DataContainer<ExpenseCategory> expenseCategory;
    DataContainer<Income> income;
    DataContainer<Expense> expense;
    DataContainer<RecurringIncome> recurringIncome;
    DataContainer<RecurringExpense> recurringExpense;
    DataContainer<SpendingBudget> spendingBudget;
};

// ---------------- Low-level Little-Endian codecs (Topic 10) ----------------

static bool writeUIntLE(std::ofstream& out, std::uint64_t value, int numBytes) {
    unsigned char bytes[8] = {};
    for (int i = 0; i < numBytes; ++i) {
        bytes[i] = static_cast<unsigned char>(value >> (8 * i));
    }
    out.write(reinterpret_cast<const char*>(bytes), numBytes);
    return static_cast<bool>(out);
}

static bool readUIntLE(std::ifstream& in, int numBytes, std::uint64_t& value) {
    unsigned char bytes[8] = {};
    if (!in.read(reinterpret_cast<char*>(bytes), numBytes)) return false;
    std::uint64_t x = 0;
    for (int i = 0; i < numBytes; ++i) {
        x |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
    }
    value = x; // Commit only after full read succeeds
    return true;
}

static bool writeInt32LE(std::ofstream& out, std::int32_t v) {
    return writeUIntLE(out, static_cast<std::uint32_t>(v), 4);
}

static bool readInt32LE(std::ifstream& in, std::int32_t& out) {
    std::uint64_t raw = 0;
    if (!readUIntLE(in, 4, raw)) return false;
    out = static_cast<std::int32_t>(static_cast<std::uint32_t>(raw));
    return true;
}

static bool readBoundedInt(std::ifstream& in, int maxVal, int& out) {
    std::uint64_t raw = 0;
    if (!readUIntLE(in, 4, raw) || raw > static_cast<std::uint64_t>(maxVal)) return false;
    out = static_cast<int>(raw);
    return true;
}

// Length-prefixed string: 4-byte byte length followed by raw bytes (Topic 10).
static bool writeString(std::ofstream& out, const std::string& text) {
    if (!writeUIntLE(out, text.size(), 4)) return false;
    if (!text.empty()) {
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    return static_cast<bool>(out);
}

static bool readString(std::ifstream& in, int maxLen, std::string& out) {
    int len = 0;
    if (!readBoundedInt(in, maxLen, len)) return false; // Validate length before allocating
    std::string buf(static_cast<size_t>(len), '\0');
    if (len > 0 && !in.read(&buf[0], len)) return false;
    out = buf;
    return true;
}

static bool writeDate(std::ofstream& out, const Date& d) {
    return writeUIntLE(out, static_cast<std::uint64_t>(d.day()), 1)
        && writeUIntLE(out, static_cast<std::uint64_t>(d.month()), 1)
        && writeUIntLE(out, static_cast<std::uint64_t>(d.year()), 2);
}

static bool readDate(std::ifstream& in, Date& out) {
    std::uint64_t d = 0, m = 0, y = 0;
    if (!readUIntLE(in, 1, d) || !readUIntLE(in, 1, m) || !readUIntLE(in, 2, y)) return false;
    int day = static_cast<int>(d);
    int month = static_cast<int>(m);
    int year = static_cast<int>(y);
    if (year < Date::MIN_YEAR || year > Date::MAX_YEAR) return false;
    if (month < 1 || month > 12) return false;
    if (day < 1 || day > Date::monthLen(month, year)) return false;
    out = Date(day, month, year);
    return true;
}

static bool readPositiveAmount(std::ifstream& in, Currency& out) {
    std::uint64_t raw = 0;
    if (!readUIntLE(in, 8, raw)) return false;
    if (raw == 0 || raw > static_cast<std::uint64_t>(FinanceService::MAX_TOTAL_VND)) return false;
    out = Currency(static_cast<long long>(raw));
    return true;
}

// ---------------- Record encoders & decoders ----------------

static bool writeTxRecord(std::ofstream& out, int id, const _transaction_base& tx) {
    return writeInt32LE(out, id)
        && writeDate(out, tx.TransDate())
        && writeUIntLE(out, static_cast<std::uint64_t>(tx.Amount().raw()), 8)
        && writeInt32LE(out, tx.SourceId())
        && writeInt32LE(out, tx.WalletId())
        && writeInt32LE(out, tx.RuleId())
        && writeString(out, tx.Desc());
}

static bool writeRuleRecord(std::ofstream& out, int id, const _recurring_transaction_base& r) {
    return writeInt32LE(out, id)
        && writeUIntLE(out, static_cast<std::uint64_t>(r.Freq()), 1)
        && writeDate(out, r.DateStr())
        && writeDate(out, r.DateEnd())
        && writeUIntLE(out, static_cast<std::uint64_t>(r.Amount().raw()), 8)
        && writeInt32LE(out, r.SourceId())
        && writeInt32LE(out, r.WalletId())
        && writeString(out, r.Desc());
}

static bool readValidNameEntry(std::ifstream& in, int& id, std::string& name) {
    return readBoundedInt(in, INT_MAX, id)
        && readString(in, FinanceService::NAME_LIMIT, name)
        && !name.empty()
        && FinanceService::isPrintable(name);
}

static bool readTxFields(std::ifstream& in, int& id, Date& date, Currency& amt,
                         int& sourceId, int& walletId, int& ruleId, std::string& desc) {
    std::int32_t src = NULL_ID, wal = NULL_ID, rul = NULL_ID;
    bool ok = readBoundedInt(in, INT_MAX, id)
           && readDate(in, date)
           && readPositiveAmount(in, amt)
           && readInt32LE(in, src) && readInt32LE(in, wal) && readInt32LE(in, rul)
           && rul >= NULL_ID
           && readString(in, FinanceService::DESCRIPTION_LIMIT, desc)
           && FinanceService::isValidDescription(desc);
    if (!ok) return false;
    sourceId = src;
    walletId = wal;
    ruleId = rul;
    return true;
}

static bool readRuleFields(std::ifstream& in, int& id, Frequency& freq, Date& dStart, Date& dEnd,
                           Currency& amt, int& sourceId, int& walletId, std::string& desc) {
    std::uint64_t freqRaw = 0;
    std::int32_t src = NULL_ID, wal = NULL_ID;
    bool ok = readBoundedInt(in, INT_MAX, id)
           && readUIntLE(in, 1, freqRaw) && freqRaw <= static_cast<std::uint64_t>(Frequency::YEARLY)
           && readDate(in, dStart) && readDate(in, dEnd) && dEnd >= dStart
           && readPositiveAmount(in, amt)
           && readInt32LE(in, src) && readInt32LE(in, wal)
           && readString(in, FinanceService::DESCRIPTION_LIMIT, desc)
           && FinanceService::isValidDescription(desc);
    if (!ok) return false;
    freq = static_cast<Frequency>(freqRaw);
    sourceId = src;
    walletId = wal;
    return true;
}

static bool writeSnapshot(std::ofstream& out) {
    out.write(MAGIC, 4);
    if (!out || !writeUIntLE(out, FORMAT_VERSION, 1)) return false;

    if (!writeUIntLE(out, static_cast<std::uint64_t>(Data::wallet.size()), 4)) return false;
    for (int i = 0; i < Data::wallet.size(); ++i) {
        const IdData<Wallet>& e = Data::wallet.atIndex(static_cast<size_t>(i));
        if (!writeInt32LE(out, e.Id()) || !writeString(out, e.Data.Name())) return false;
    }

    if (!writeUIntLE(out, static_cast<std::uint64_t>(Data::incomeSource.size()), 4)) return false;
    for (int i = 0; i < Data::incomeSource.size(); ++i) {
        const IdData<IncomeSource>& e = Data::incomeSource.atIndex(static_cast<size_t>(i));
        if (!writeInt32LE(out, e.Id()) || !writeString(out, e.Data.Name())) return false;
    }

    if (!writeUIntLE(out, static_cast<std::uint64_t>(Data::expenseCategory.size()), 4)) return false;
    for (int i = 0; i < Data::expenseCategory.size(); ++i) {
        const IdData<ExpenseCategory>& e = Data::expenseCategory.atIndex(static_cast<size_t>(i));
        if (!writeInt32LE(out, e.Id()) || !writeString(out, e.Data.Name())) return false;
    }

    if (!writeUIntLE(out, static_cast<std::uint64_t>(Data::recurringIncome.size()), 4)) return false;
    for (int i = 0; i < Data::recurringIncome.size(); ++i) {
        const IdData<RecurringIncome>& e = Data::recurringIncome.atIndex(static_cast<size_t>(i));
        if (!writeRuleRecord(out, e.Id(), e.Data)) return false;
    }

    if (!writeUIntLE(out, static_cast<std::uint64_t>(Data::recurringExpense.size()), 4)) return false;
    for (int i = 0; i < Data::recurringExpense.size(); ++i) {
        const IdData<RecurringExpense>& e = Data::recurringExpense.atIndex(static_cast<size_t>(i));
        if (!writeRuleRecord(out, e.Id(), e.Data)) return false;
    }

    if (!writeUIntLE(out, static_cast<std::uint64_t>(Data::income.size()), 4)) return false;
    for (int i = 0; i < Data::income.size(); ++i) {
        const IdData<Income>& e = Data::income.atIndex(static_cast<size_t>(i));
        if (!writeTxRecord(out, e.Id(), e.Data)) return false;
    }

    if (!writeUIntLE(out, static_cast<std::uint64_t>(Data::expense.size()), 4)) return false;
    for (int i = 0; i < Data::expense.size(); ++i) {
        const IdData<Expense>& e = Data::expense.atIndex(static_cast<size_t>(i));
        if (!writeTxRecord(out, e.Id(), e.Data)) return false;
    }
    if (!writeUIntLE(out, static_cast<std::uint64_t>(Data::spendingBudget.size()), 4)) return false;
    for (const auto& entry : Data::spendingBudget) {
        if (!writeInt32LE(out, entry.Id()) || !writeDate(out, entry.Data.month)
            || !writeInt32LE(out, entry.Data.categoryId)
            || !writeUIntLE(out, static_cast<std::uint64_t>(entry.Data.limit.raw()), 8)) return false;
    }
    return true;
}

static bool readSnapshot(std::ifstream& in, Snapshot& snap) {
    // 1. Validate magic bytes and version before reading any records (Topic 10).
    char magic[4] = {};
    std::uint64_t version = 0;
    if (!in.read(magic, 4)) return false;
    for (int i = 0; i < 4; ++i) {
        if (magic[i] != MAGIC[i]) return false;
    }
    if (!readUIntLE(in, 1, version) || (version != 2 && version != FORMAT_VERSION)) return false;

    // 2. Read master data lists.
    int count = 0;
    if (!readBoundedInt(in, FinanceService::ITEM_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0;
        std::string name;
        if (!readValidNameEntry(in, id, name) || !snap.wallet.loadEntry(id, Wallet(name)))
            return false;
    }

    if (!readBoundedInt(in, FinanceService::ITEM_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0;
        std::string name;
        if (!readValidNameEntry(in, id, name) || !snap.incomeSource.loadEntry(id, IncomeSource(name)))
            return false;
    }

    if (!readBoundedInt(in, FinanceService::ITEM_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0;
        std::string name;
        if (!readValidNameEntry(in, id, name) || !snap.expenseCategory.loadEntry(id, ExpenseCategory(name)))
            return false;
    }

    // 3. Read recurring rules and validate foreign keys.
    if (!readBoundedInt(in, FinanceService::RULE_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0, src = NULL_ID, wal = NULL_ID;
        Frequency freq = Frequency::MONTHLY;
        Date dStart, dEnd;
        Currency amt;
        std::string desc;
        if (!readRuleFields(in, id, freq, dStart, dEnd, amt, src, wal, desc)) return false;
        if (!snap.wallet.hasEntry(wal) || !snap.incomeSource.hasEntry(src)) return false;
        if (!snap.recurringIncome.loadEntry(id, RecurringIncome(freq, dStart, dEnd, amt, src, wal, desc)))
            return false;
    }

    if (!readBoundedInt(in, FinanceService::RULE_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0, src = NULL_ID, wal = NULL_ID;
        Frequency freq = Frequency::MONTHLY;
        Date dStart, dEnd;
        Currency amt;
        std::string desc;
        if (!readRuleFields(in, id, freq, dStart, dEnd, amt, src, wal, desc)) return false;
        if (!snap.wallet.hasEntry(wal) || !snap.expenseCategory.hasEntry(src)) return false;
        if (!snap.recurringExpense.loadEntry(id, RecurringExpense(freq, dStart, dEnd, amt, src, wal, desc)))
            return false;
    }
    if (snap.recurringIncome.size() + snap.recurringExpense.size() > FinanceService::RULE_LIMIT)
        return false;

    // 4. Read transactions, check totals against overflow, and reserve referenced rule IDs.
    long long incomeTotal = 0;
    if (!readBoundedInt(in, FinanceService::TRANSACTION_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0, src = NULL_ID, wal = NULL_ID, rul = NULL_ID;
        Date date;
        Currency amt;
        std::string desc;
        if (!readTxFields(in, id, date, amt, src, wal, rul, desc)) return false;
        if (!snap.wallet.hasEntry(wal) || !snap.incomeSource.hasEntry(src)) return false;
        if (incomeTotal > FinanceService::MAX_TOTAL_VND - amt.raw()) return false;
        incomeTotal += amt.raw();
        snap.recurringIncome.reserveId(rul);
        if (!snap.income.loadEntry(id, Income(date, amt, src, wal, desc, rul))) return false;
    }

    long long expenseTotal = 0;
    if (!readBoundedInt(in, FinanceService::TRANSACTION_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0, src = NULL_ID, wal = NULL_ID, rul = NULL_ID;
        Date date;
        Currency amt;
        std::string desc;
        if (!readTxFields(in, id, date, amt, src, wal, rul, desc)) return false;
        if (!snap.wallet.hasEntry(wal) || !snap.expenseCategory.hasEntry(src)) return false;
        if (expenseTotal > FinanceService::MAX_TOTAL_VND - amt.raw()) return false;
        expenseTotal += amt.raw();
        snap.recurringExpense.reserveId(rul);
        if (!snap.expense.loadEntry(id, Expense(date, amt, src, wal, desc, rul))) return false;
    }
    if (snap.income.size() + snap.expense.size() > FinanceService::TRANSACTION_LIMIT)
        return false;

    if (version >= 3) {
        if (!readBoundedInt(in, StatisticService::BUDGET_LIMIT, count)) return false;
        for (int i = 0; i < count; ++i) {
            int id = 0;
            std::int32_t category = NULL_ID;
            SpendingBudget budget;
            if (!readBoundedInt(in, INT_MAX, id) || !readDate(in, budget.month)
                || budget.month.day() != 1 || !readInt32LE(in, category)
                || !readPositiveAmount(in, budget.limit)) return false;
            if (category != NULL_ID && !snap.expenseCategory.hasEntry(category)) return false;
            budget.categoryId = category;
            for (const auto& entry : snap.spendingBudget) {
                if (entry.Data.month == budget.month && entry.Data.categoryId == category) return false;
            }
            if (!snap.spendingBudget.loadEntry(id, budget)) return false;
        }
    }

    // 5. Reject trailing junk bytes after the last declared record (Topic 10).
    char trailing = 0;
    if (in.read(&trailing, 1)) return false;
    return in.eof() && !in.bad();
}

namespace StorageService {

LoadStatus deserializeData(const std::string& path, std::string& error) {
    error.clear();
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return LoadStatus::Missing;
    }

    // Load into a temporary Snapshot first so a corrupt file leaves Data::* untouched (Topic 8).
    Snapshot snap;
    if (!readSnapshot(file, snap)) {
        error = "Data file is incomplete, damaged, or unsupported: " + path;
        return LoadStatus::LoadError;
    }

    Data::wallet.swapWith(snap.wallet);
    Data::incomeSource.swapWith(snap.incomeSource);
    Data::expenseCategory.swapWith(snap.expenseCategory);
    Data::recurringIncome.swapWith(snap.recurringIncome);
    Data::recurringExpense.swapWith(snap.recurringExpense);
    Data::income.swapWith(snap.income);
    Data::expense.swapWith(snap.expense);
    Data::spendingBudget.swapWith(snap.spendingBudget);
    return LoadStatus::Loaded;
}

bool serializeData(const std::string& path, std::string& error) {
    error.clear();
    const std::string tempPath = path + ".tmp";

    // Write to a temporary file first and check close() before replacing the target (Topic 8).
    std::ofstream file(tempPath, std::ios::binary | std::ios::trunc);
    if (!file) {
        error = "Could not create temporary file: " + tempPath;
        return false;
    }
    bool ok = writeSnapshot(file);
    file.close();
    if (!ok || !file) {
        std::remove(tempPath.c_str());
        error = "Write failed while saving " + path;
        return false;
    }

    // On Windows std::rename fails if the target exists, so remove target right before rename.
    std::remove(path.c_str());
    if (std::rename(tempPath.c_str(), path.c_str()) != 0) {
        std::remove(tempPath.c_str());
        error = "Could not replace " + path;
        return false;
    }
    return true;
}

} // namespace StorageService
