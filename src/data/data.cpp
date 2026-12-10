#include "data/data.h"
#include "core/BinaryIO.h"
#include "service/FinanceService.h"
#include "service/StatisticService.h"
#include <climits>
#include <cstdint>
#include <cstdio>
#include <fstream>

namespace {

// File layout (all multi-byte integers are Little-Endian):
//   Header: magic "PFM!" (4 bytes) + version (1 byte)
//   Sections in order: wallets, incomeSources, expenseCategories,
//                      recurringIncomes, recurringExpenses, incomes, expenses,
//                      spendingBudgets (v3 only)
constexpr char MAGIC[4] = {'P', 'F', 'M', '!'};
constexpr int FORMAT_VERSION = 3; // v2 files remain readable; v3 appends budgets.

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

// ---------------- Domain-level codecs ----------------

bool writeDate(std::ostream& out, const Date& d) {
    return BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(d.day()), 1)
        && BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(d.month()), 1)
        && BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(d.year()), 2);
}

bool readDate(std::istream& in, Date& out) {
    std::uint64_t d = 0, m = 0, y = 0;
    if (!BinaryIO::readUIntLE(in, 1, d)
        || !BinaryIO::readUIntLE(in, 1, m)
        || !BinaryIO::readUIntLE(in, 2, y)) {
        return false;
    }
    int day = static_cast<int>(d);
    int month = static_cast<int>(m);
    int year = static_cast<int>(y);
    if (year < Date::MIN_YEAR || year > Date::MAX_YEAR) return false;
    if (month < 1 || month > 12) return false;
    if (day < 1 || day > Date::monthLen(month, year)) return false;
    out = Date(day, month, year);
    return true;
}

bool readPositiveAmount(std::istream& in, Currency& out) {
    std::uint64_t raw = 0;
    if (!BinaryIO::readUIntLE(in, 8, raw)) return false;
    if (raw == 0 || raw > static_cast<std::uint64_t>(FinanceService::MAX_TOTAL_VND)) return false;
    out = Currency(static_cast<long long>(raw));
    return true;
}

// ---------------- Record encoders & decoders ----------------

bool writeTxRecord(std::ostream& out, int id, const _transaction_base& tx) {
    return BinaryIO::writeInt32LE(out, id)
        && writeDate(out, tx.TransDate())
        && BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(tx.Amount().raw()), 8)
        && BinaryIO::writeInt32LE(out, tx.SourceId())
        && BinaryIO::writeInt32LE(out, tx.WalletId())
        && BinaryIO::writeInt32LE(out, tx.RuleId())
        && BinaryIO::writeString(out, tx.Desc());
}

bool writeRuleRecord(std::ostream& out, int id, const _recurring_transaction_base& r) {
    return BinaryIO::writeInt32LE(out, id)
        && BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(r.Freq()), 1)
        && writeDate(out, r.DateStr())
        && writeDate(out, r.DateEnd())
        && BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(r.Amount().raw()), 8)
        && BinaryIO::writeInt32LE(out, r.SourceId())
        && BinaryIO::writeInt32LE(out, r.WalletId())
        && BinaryIO::writeString(out, r.Desc());
}

bool readValidNameEntry(std::istream& in, int& id, std::string& name) {
    return BinaryIO::readBoundedInt(in, INT_MAX, id)
        && BinaryIO::readString(in, FinanceService::NAME_LIMIT, name)
        && !name.empty()
        && FinanceService::isPrintable(name);
}

bool readTxFields(std::istream& in, int& id, Date& date, Currency& amt,
                  int& sourceId, int& walletId, int& ruleId, std::string& desc) {
    std::int32_t src = NULL_ID, wal = NULL_ID, rul = NULL_ID;
    bool ok = BinaryIO::readBoundedInt(in, INT_MAX, id)
           && readDate(in, date)
           && readPositiveAmount(in, amt)
           && BinaryIO::readInt32LE(in, src)
           && BinaryIO::readInt32LE(in, wal)
           && BinaryIO::readInt32LE(in, rul)
           && rul >= NULL_ID
           && BinaryIO::readString(in, FinanceService::DESCRIPTION_LIMIT, desc)
           && FinanceService::isValidDescription(desc);
    if (!ok) return false;
    sourceId = src;
    walletId = wal;
    ruleId = rul;
    return true;
}

bool readRuleFields(std::istream& in, int& id, Frequency& freq, Date& dStart, Date& dEnd,
                    Currency& amt, int& sourceId, int& walletId, std::string& desc) {
    std::uint64_t freqRaw = 0;
    std::int32_t src = NULL_ID, wal = NULL_ID;
    bool ok = BinaryIO::readBoundedInt(in, INT_MAX, id)
           && BinaryIO::readUIntLE(in, 1, freqRaw)
           && freqRaw <= static_cast<std::uint64_t>(Frequency::YEARLY)
           && readDate(in, dStart)
           && readDate(in, dEnd)
           && dEnd >= dStart
           && readPositiveAmount(in, amt)
           && BinaryIO::readInt32LE(in, src)
           && BinaryIO::readInt32LE(in, wal)
           && BinaryIO::readString(in, FinanceService::DESCRIPTION_LIMIT, desc)
           && FinanceService::isValidDescription(desc);
    if (!ok) return false;
    freq = static_cast<Frequency>(freqRaw);
    sourceId = src;
    walletId = wal;
    return true;
}

bool writeSnapshot(std::ostream& out) {
    out.write(MAGIC, 4);
    if (!out || !BinaryIO::writeUIntLE(out, FORMAT_VERSION, 1)) return false;

    if (!BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(Data::wallet.size()), 4)) return false;
    for (int i = 0; i < Data::wallet.size(); ++i) {
        const IdData<Wallet>& e = Data::wallet.atIndex(static_cast<std::size_t>(i));
        if (!BinaryIO::writeInt32LE(out, e.Id()) || !BinaryIO::writeString(out, e.Data.Name())) return false;
    }

    if (!BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(Data::incomeSource.size()), 4)) return false;
    for (int i = 0; i < Data::incomeSource.size(); ++i) {
        const IdData<IncomeSource>& e = Data::incomeSource.atIndex(static_cast<std::size_t>(i));
        if (!BinaryIO::writeInt32LE(out, e.Id()) || !BinaryIO::writeString(out, e.Data.Name())) return false;
    }

    if (!BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(Data::expenseCategory.size()), 4)) return false;
    for (int i = 0; i < Data::expenseCategory.size(); ++i) {
        const IdData<ExpenseCategory>& e = Data::expenseCategory.atIndex(static_cast<std::size_t>(i));
        if (!BinaryIO::writeInt32LE(out, e.Id()) || !BinaryIO::writeString(out, e.Data.Name())) return false;
    }

    if (!BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(Data::recurringIncome.size()), 4)) return false;
    for (int i = 0; i < Data::recurringIncome.size(); ++i) {
        const IdData<RecurringIncome>& e = Data::recurringIncome.atIndex(static_cast<std::size_t>(i));
        if (!writeRuleRecord(out, e.Id(), e.Data)) return false;
    }

    if (!BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(Data::recurringExpense.size()), 4)) return false;
    for (int i = 0; i < Data::recurringExpense.size(); ++i) {
        const IdData<RecurringExpense>& e = Data::recurringExpense.atIndex(static_cast<std::size_t>(i));
        if (!writeRuleRecord(out, e.Id(), e.Data)) return false;
    }

    if (!BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(Data::income.size()), 4)) return false;
    for (int i = 0; i < Data::income.size(); ++i) {
        const IdData<Income>& e = Data::income.atIndex(static_cast<std::size_t>(i));
        if (!writeTxRecord(out, e.Id(), e.Data)) return false;
    }

    if (!BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(Data::expense.size()), 4)) return false;
    for (int i = 0; i < Data::expense.size(); ++i) {
        const IdData<Expense>& e = Data::expense.atIndex(static_cast<std::size_t>(i));
        if (!writeTxRecord(out, e.Id(), e.Data)) return false;
    }

    if (!BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(Data::spendingBudget.size()), 4)) return false;
    for (const auto& entry : Data::spendingBudget) {
        if (!BinaryIO::writeInt32LE(out, entry.Id())
            || !writeDate(out, entry.Data.month)
            || !BinaryIO::writeInt32LE(out, entry.Data.categoryId)
            || !BinaryIO::writeUIntLE(out, static_cast<std::uint64_t>(entry.Data.limit.raw()), 8)) {
            return false;
        }
    }
    return true;
}

bool readSnapshot(std::istream& in, Snapshot& snap) {
    // 1. Validate magic bytes and version before reading any records.
    char magic[4] = {};
    std::uint64_t version = 0;
    if (!in.read(magic, 4)) return false;
    for (int i = 0; i < 4; ++i) {
        if (magic[i] != MAGIC[i]) return false;
    }
    if (!BinaryIO::readUIntLE(in, 1, version) || (version != 2 && version != FORMAT_VERSION)) return false;

    // 2. Read master data lists.
    int count = 0;
    if (!BinaryIO::readBoundedInt(in, FinanceService::ITEM_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0;
        std::string name;
        if (!readValidNameEntry(in, id, name) || !snap.wallet.loadEntry(id, Wallet(name)))
            return false;
    }

    if (!BinaryIO::readBoundedInt(in, FinanceService::ITEM_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0;
        std::string name;
        if (!readValidNameEntry(in, id, name) || !snap.incomeSource.loadEntry(id, IncomeSource(name)))
            return false;
    }

    if (!BinaryIO::readBoundedInt(in, FinanceService::ITEM_LIMIT, count)) return false;
    for (int i = 0; i < count; ++i) {
        int id = 0;
        std::string name;
        if (!readValidNameEntry(in, id, name) || !snap.expenseCategory.loadEntry(id, ExpenseCategory(name)))
            return false;
    }

    // 3. Read recurring rules and validate foreign keys.
    if (!BinaryIO::readBoundedInt(in, FinanceService::RULE_LIMIT, count)) return false;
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

    if (!BinaryIO::readBoundedInt(in, FinanceService::RULE_LIMIT, count)) return false;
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
    if (!BinaryIO::readBoundedInt(in, FinanceService::TRANSACTION_LIMIT, count)) return false;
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
    if (!BinaryIO::readBoundedInt(in, FinanceService::TRANSACTION_LIMIT, count)) return false;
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
        if (!BinaryIO::readBoundedInt(in, StatisticService::BUDGET_LIMIT, count)) return false;
        for (int i = 0; i < count; ++i) {
            int id = 0;
            std::int32_t category = NULL_ID;
            SpendingBudget budget;
            if (!BinaryIO::readBoundedInt(in, INT_MAX, id)
                || !readDate(in, budget.month)
                || budget.month.day() != 1
                || !BinaryIO::readInt32LE(in, category)
                || !readPositiveAmount(in, budget.limit)) {
                return false;
            }
            if (category != NULL_ID && !snap.expenseCategory.hasEntry(category)) return false;
            budget.categoryId = category;
            for (const auto& entry : snap.spendingBudget) {
                if (entry.Data.month == budget.month && entry.Data.categoryId == category) return false;
            }
            if (!snap.spendingBudget.loadEntry(id, budget)) return false;
        }
    }

    // 5. Reject trailing junk bytes after the last declared record.
    char trailing = 0;
    if (in.read(&trailing, 1)) return false;
    return in.eof() && !in.bad();
}

} // namespace

namespace Data {

LoadStatus deserializeData(const std::string& path, std::string& error) {
    error.clear();
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return LoadStatus::Missing;
    }

    // Load into a temporary Snapshot first so a corrupt file leaves Data::* untouched.
    Snapshot snap;
    if (!readSnapshot(file, snap)) {
        error = "Data file is incomplete, damaged, or unsupported: " + path;
        return LoadStatus::LoadError;
    }

    wallet.swapWith(snap.wallet);
    incomeSource.swapWith(snap.incomeSource);
    expenseCategory.swapWith(snap.expenseCategory);
    recurringIncome.swapWith(snap.recurringIncome);
    recurringExpense.swapWith(snap.recurringExpense);
    income.swapWith(snap.income);
    expense.swapWith(snap.expense);
    spendingBudget.swapWith(snap.spendingBudget);
    return LoadStatus::Loaded;
}

LoadStatus deserializeData(std::string& error) {
    return deserializeData(SAVE_PATH, error);
}

bool serializeData(const std::string& path, std::string& error) {
    error.clear();
    const std::string tempPath = path + ".tmp";

    // Write to a temporary file first and check close() before replacing the target.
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

bool serializeData(std::string& error) {
    return serializeData(SAVE_PATH, error);
}

bool saveIfAuto(const std::string& path, std::string& error) {
    if (!autoSave) {
        error.clear();
        return true;
    }
    return serializeData(path, error);
}

bool saveIfAuto(std::string& error) {
    return saveIfAuto(SAVE_PATH, error);
}

void clearAll() {
    Snapshot empty;
    wallet.swapWith(empty.wallet);
    incomeSource.swapWith(empty.incomeSource);
    expenseCategory.swapWith(empty.expenseCategory);
    recurringIncome.swapWith(empty.recurringIncome);
    recurringExpense.swapWith(empty.recurringExpense);
    income.swapWith(empty.income);
    expense.swapWith(empty.expense);
    spendingBudget.swapWith(empty.spendingBudget);
}

} // namespace Data