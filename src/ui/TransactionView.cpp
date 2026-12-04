#include "ui/TransactionView.h"
#include "core/Date.h"
#include "data/data.h"
#include "service/FinanceService.h"
#include "ui/Display.h"
#include "ui/Format.h"
#include <iostream>

static void printTransactionRow(int rowNum, const FinanceService::TransactionItem& tx) {
    std::string wName = FinanceService::walletName(tx.walletId);
    std::string cName = tx.isIncome
        ? FinanceService::incomeSourceName(tx.sourceId)
        : FinanceService::expenseCategoryName(tx.sourceId);
    std::string amt = (tx.isIncome ? "+" : "-") + Format::money(tx.amount);

    ColorRole amtRole = tx.isIncome ? ColorRole::Income : ColorRole::Expense;
    std::cout << "  " << Format::colorize(std::to_string(rowNum) + ".", ColorRole::Accent)
              << " " << Format::colorize(tx.date.toPaddedString(), ColorRole::Muted)
              << "  " << Format::colorize(amt, amtRole) << "  |  " << cName << "  |  " << wName;
    if (tx.ruleId != NULL_ID) std::cout << Format::colorize(" [recurring]", ColorRole::Accent);
    std::cout << '\n';
    if (!tx.description.empty()) {
        std::cout << "     " << Format::colorize("Note: " + tx.description, ColorRole::Muted) << '\n';
    }
}

static InputStatus askFields(bool askType, bool& isIncome, Date& date, int& walletId,
                             int& sourceId, Currency& amount, std::string& desc,
                             std::string& message) {
    if (Data::wallet.empty()) {
        message = "Add a wallet before recording a transaction.";
        return InputStatus::Cancel;
    }
    if (askType) {
        Display::notice("1. Income    2. Expense    0. Back");
        int type = 0;
        InputStatus s = Input::readInt("Transaction type", 0, 2, type);
        if (s != InputStatus::Ok) return s;
        if (type == 0) return InputStatus::Cancel;
        isIncome = (type == 1);
    }
    if (isIncome && Data::incomeSource.empty()) {
        message = "Add an income source first.";
        return InputStatus::Cancel;
    }
    if (!isIncome && Data::expenseCategory.empty()) {
        message = "Add an expense category first.";
        return InputStatus::Cancel;
    }

    InputStatus s = Input::readDate("Transaction date", false, Date::today(), Date(), date);
    if (s != InputStatus::Ok) return s;
    s = Input::chooseWallet("Wallet", false, walletId);
    if (s != InputStatus::Ok) return s;
    s = isIncome ? Input::chooseIncomeSource("Income source", sourceId)
                 : Input::chooseExpenseCategory("Expense category", sourceId);
    if (s != InputStatus::Ok) return s;
    s = Input::readAmount("Amount in VND (e.g. 50000, 50k, 1m)", amount);
    if (s != InputStatus::Ok) return s;
    return Input::readDescription("Description", desc);
}

namespace TransactionView {

InputStatus recordTransaction(bool& changed, std::string& message) {
    changed = false;
    Display::title("Add Transaction");
    bool isIncome = true;
    Date date;
    int walletId = NULL_ID, sourceId = NULL_ID;
    Currency amount;
    std::string desc;

    InputStatus s = askFields(true, isIncome, date, walletId, sourceId, amount, desc, message);
    if (s != InputStatus::Ok) return s;

    bool ok = isIncome
        ? FinanceService::addIncome(Income(date, amount, sourceId, walletId, desc))
        : FinanceService::addExpense(Expense(date, amount, sourceId, walletId, desc));
    if (!ok) {
        message = "Could not record transaction. Check fields or transaction limit.";
        return InputStatus::Ok;
    }
    changed = true;
    message = "Recorded " + Format::money(amount)
            + (isIncome ? " income in " : " expense in ")
            + FinanceService::walletName(walletId) + ".";
    return InputStatus::Ok;
}

InputStatus showHistory(bool& changed, std::string& message) {
    changed = false;
    constexpr int PAGE_SIZE = 6;
    int page = 0;

    while (true) {
        Display::title("Transaction History");
        DynamicArray<FinanceService::TransactionItem> items =
            FinanceService::getAllTransactionsSorted();
        if (items.empty()) {
            Display::notice("No transactions yet.");
            return Input::pause();
        }

        int total = static_cast<int>(items.size());
        int pages = (total + PAGE_SIZE - 1) / PAGE_SIZE;
        if (page >= pages) page = pages - 1;
        int start = page * PAGE_SIZE;
        int end = (start + PAGE_SIZE < total) ? (start + PAGE_SIZE) : total;

        Display::section("Newest first | Page " + std::to_string(page + 1)
                         + "/" + std::to_string(pages));
        for (int i = start; i < end; ++i) {
            printTransactionRow(i - start + 1, items[static_cast<size_t>(i)]);
        }

        Display::section("Actions");
        Display::notice("1. Older   2. Newer   3. Edit   4. Delete   0. Back");
        int action = 0;
        InputStatus s = Input::readInt("Select", 0, 4, action);
        if (s != InputStatus::Ok || action == 0) return s;
        if (action == 1) { if (page + 1 < pages) ++page; continue; }
        if (action == 2) { if (page > 0) --page; continue; }

        int pick = 0;
        s = Input::readInt("Row number on this page", 1, end - start, pick);
        if (s != InputStatus::Ok) return s;
        const FinanceService::TransactionItem& target = items[static_cast<size_t>(start + pick - 1)];

        if (action == 3) {
            Display::title(target.isIncome ? "Edit Income" : "Edit Expense");
            bool isIncome = target.isIncome;
            Date date;
            int walletId = NULL_ID, sourceId = NULL_ID;
            Currency amount;
            std::string desc;
            s = askFields(false, isIncome, date, walletId, sourceId, amount, desc, message);
            if (s != InputStatus::Ok) return s;

            changed = isIncome
                ? FinanceService::updateIncome(target.id, Income(date, amount, sourceId, walletId, desc, target.ruleId))
                : FinanceService::updateExpense(target.id, Expense(date, amount, sourceId, walletId, desc, target.ruleId));
            message = changed ? "Transaction updated." : "Could not update transaction.";
            return InputStatus::Ok;
        }

        int confirm = 0;
        s = Input::readInt("Delete this transaction? [1] Delete  [0] Keep", 0, 1, confirm);
        if (s != InputStatus::Ok) return s;
        if (confirm == 0) continue;

        changed = target.isIncome ? FinanceService::deleteIncome(target.id)
                                  : FinanceService::deleteExpense(target.id);
        message = changed ? "Transaction deleted." : "Could not delete transaction.";
        return InputStatus::Ok;
    }
}

} // namespace TransactionView