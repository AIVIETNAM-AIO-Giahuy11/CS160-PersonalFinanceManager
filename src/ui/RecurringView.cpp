#include "ui/RecurringView.h"
#include "core/Date.h"
#include "core/DynamicArray.h"
#include "data/data.h"
#include "service/FinanceService.h"
#include "service/RecurringService.h"
#include "ui/Display.h"
#include "ui/Format.h"
#include <iostream>

struct RuleRef {
    int id = NULL_ID;
    bool isIncome = true;
};

static void printRuleRow(int rowNum, bool isIncome, const _recurring_transaction_base& r) {
    std::string wName = FinanceService::walletName(r.WalletId());
    std::string cName = isIncome
        ? FinanceService::incomeSourceName(r.SourceId())
        : FinanceService::expenseCategoryName(r.SourceId());
    std::string amt = (isIncome ? "+" : "-") + Format::money(r.Amount());
    std::string endStr = (r.DateEnd() != Date(31, 12, Date::MAX_YEAR))
        ? r.DateEnd().toPaddedString()
        : "No end date";

    ColorRole amtRole = isIncome ? ColorRole::Income : ColorRole::Expense;
    std::cout << "  " << Format::colorize(std::to_string(rowNum) + ".", ColorRole::Accent)
              << " " << Format::colorize("[" + RecurringService::frequencyName(r.Freq()) + "]", ColorRole::Muted)
              << " " << Format::colorize(amt, amtRole) << "  |  " << cName << "  |  " << wName << '\n'
              << "     " << Format::colorize(r.DateStr().toPaddedString() + " -> " + endStr, ColorRole::Muted) << '\n';
    if (!r.Desc().empty()) {
        std::cout << "     " << Format::colorize("Note: " + r.Desc(), ColorRole::Muted) << '\n';
    }
}

static InputStatus addSchedule(bool& changed, std::string& message) {
    if (Data::wallet.empty()) {
        message = "Add a wallet before creating a recurring schedule.";
        return InputStatus::Ok;
    }
    Display::notice("1. Recurring Income    2. Recurring Expense    0. Back");
    int type = 0;
    InputStatus s = Input::readInt("Schedule type", 0, 2, type);
    if (s != InputStatus::Ok || type == 0) return s;

    bool isIncome = (type == 1);
    if (isIncome && Data::incomeSource.empty()) {
        message = "Add an income source first.";
        return InputStatus::Ok;
    }
    if (!isIncome && Data::expenseCategory.empty()) {
        message = "Add an expense category first.";
        return InputStatus::Ok;
    }

    int walletId = NULL_ID, sourceId = NULL_ID, freqChoice = 3;
    Currency amount;
    std::string desc;
    Date start, end;

    s = Input::chooseWallet("Wallet", false, walletId);
    if (s != InputStatus::Ok) return s;
    s = isIncome ? Input::chooseIncomeSource("Income source", sourceId)
                 : Input::chooseExpenseCategory("Expense category", sourceId);
    if (s != InputStatus::Ok) return s;
    s = Input::readAmount("Amount in VND (e.g. 50000, 50k, 1m)", amount);
    if (s != InputStatus::Ok) return s;
    s = Input::readDescription("Description", desc);
    if (s != InputStatus::Ok) return s;

    Display::notice("1. Daily   2. Weekly   3. Monthly   4. Yearly");
    s = Input::readInt("Frequency", 1, 4, freqChoice);
    if (s != InputStatus::Ok) return s;
    Frequency freq = static_cast<Frequency>(freqChoice - 1);

    s = Input::readDate("Start date", false, Date::today(), Date(), start);
    if (s != InputStatus::Ok) return s;
    s = Input::readDate("End date", true, Date(31, 12, Date::MAX_YEAR), start, end);
    if (s != InputStatus::Ok) return s;

    bool added = isIncome
        ? RecurringService::addRecurringIncome(RecurringIncome(freq, start, end, amount, sourceId, walletId, desc))
        : RecurringService::addRecurringExpense(RecurringExpense(freq, start, end, amount, sourceId, walletId, desc));
    if (!added) {
        message = "Could not add recurring schedule.";
        return InputStatus::Ok;
    }

    changed = true;
    int posted = RecurringService::syncForCurrentMonth(Date::today());
    if (posted < 0) message = "Schedule added, but transaction limit prevented posting due entries.";
    else if (posted > 0) message = "Schedule added and auto-posted " + std::to_string(posted) + " due transaction(s).";
    else message = "Recurring schedule added.";
    return InputStatus::Ok;
}

namespace RecurringView {

InputStatus show(bool& changed, std::string& message) {
    changed = false;
    Display::title("Recurring Transactions");

    DynamicArray<RuleRef> refs;
    int row = 1;
    for (int i = 0; i < Data::recurringIncome.size(); ++i) {
        const IdData<RecurringIncome>& e = Data::recurringIncome.atIndex(static_cast<size_t>(i));
        printRuleRow(row++, true, e.Data);
        refs.push_back(RuleRef{e.Id(), true});
    }
    for (int i = 0; i < Data::recurringExpense.size(); ++i) {
        const IdData<RecurringExpense>& e = Data::recurringExpense.atIndex(static_cast<size_t>(i));
        printRuleRow(row++, false, e.Data);
        refs.push_back(RuleRef{e.Id(), false});
    }
    if (refs.empty()) Display::notice("No recurring schedules yet.");

    Display::section("Actions");
    Display::notice("1. Add schedule    2. Delete schedule    0. Back");
    int action = 0;
    InputStatus s = Input::readInt("Action", 0, 2, action);
    if (s != InputStatus::Ok || action == 0) return s;
    if (action == 1) return addSchedule(changed, message);

    if (refs.empty()) {
        message = "No schedules to delete.";
        return InputStatus::Ok;
    }
    int pick = 0;
    s = Input::readInt("Schedule number", 1, static_cast<int>(refs.size()), pick);
    if (s != InputStatus::Ok) return s;

    int confirm = 0;
    s = Input::readInt("Delete this schedule? [1] Delete  [0] Keep", 0, 1, confirm);
    if (s != InputStatus::Ok || confirm == 0) return s;

    const RuleRef& target = refs[static_cast<size_t>(pick - 1)];
    changed = target.isIncome ? RecurringService::deleteRecurringIncome(target.id)
                              : RecurringService::deleteRecurringExpense(target.id);
    message = changed ? "Recurring schedule deleted." : "Could not delete schedule.";
    return InputStatus::Ok;
}

} // namespace RecurringView