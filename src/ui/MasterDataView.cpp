#include "ui/MasterDataView.h"
#include "data/data.h"
#include "service/FinanceService.h"
#include "ui/Display.h"
#include "ui/Sound.h"
#include "ui/miniaudio.h"
namespace MasterDataView {

static std::string kindTitle(Kind kind) {
    if (kind == Kind::Wallet) return "Wallets";
    if (kind == Kind::IncomeSource) return "Income Sources";
    return "Expense Categories";
}

static InputStatus pickTargetId(Kind kind, int& outId, std::string& outName) {
    int count = 0;
    if (kind == Kind::Wallet) count = Data::wallet.size();
    else if (kind == Kind::IncomeSource) count = Data::incomeSource.size();
    else count = Data::expenseCategory.size();

    int pick = 0;
    InputStatus status = Input::readInt("Item number", 1, count, pick);
    if (status != InputStatus::Ok) return status;

    size_t idx = static_cast<size_t>(pick - 1);
    if (kind == Kind::Wallet) {
        outId = Data::wallet.atIndex(idx).Id();
        outName = FinanceService::walletName(outId);
    } else if (kind == Kind::IncomeSource) {
        outId = Data::incomeSource.atIndex(idx).Id();
        outName = FinanceService::incomeSourceName(outId);
    } else {
        outId = Data::expenseCategory.atIndex(idx).Id();
        outName = FinanceService::expenseCategoryName(outId);
    }
    return InputStatus::Ok;
}

InputStatus show(Kind kind, bool& changed, std::string& message) {
    changed = false;
    Display::title(kindTitle(kind));
    if (kind == Kind::Wallet) Display::walletList(Data::wallet);
    else if (kind == Kind::IncomeSource) Display::incomeSourceList(Data::incomeSource);
    else Display::expenseCategoryList(Data::expenseCategory);

    Display::section("Actions");
    Display::notice("1. Add    2. Rename    3. Delete    0. Back");
    int action = 0;
    InputStatus status = Input::readInt("Action", 0, 3, action);
    if (status != InputStatus::Ok || action == 0) return status;

    int count = (kind == Kind::Wallet) ? Data::wallet.size()
              : (kind == Kind::IncomeSource ? Data::incomeSource.size() : Data::expenseCategory.size());
    if (action != 1 && count == 0) {
        message = "No items available.";
        return InputStatus::Ok;
    }

    int targetId = NULL_ID;
    std::string oldName;
    if (action != 1) {
        status = pickTargetId(kind, targetId, oldName);
        if (status != InputStatus::Ok) return status;
    }

    if (action == 3) {
        bool used = (kind == Kind::Wallet) ? FinanceService::isWalletInUse(targetId)
                  : (kind == Kind::IncomeSource ? FinanceService::isIncomeSourceInUse(targetId)
                                                : FinanceService::isExpenseCategoryInUse(targetId));
        if (used) {
            message = "Cannot delete \"" + oldName + "\" because it is used by existing records.";
            return InputStatus::Ok;
        }
        int confirm = 0;
        status = Input::readInt("Delete \"" + oldName + "\"? [1] Delete  [0] Keep", 0, 1, confirm);
        if (status != InputStatus::Ok || confirm == 0) return status;

        changed = (kind == Kind::Wallet) ? FinanceService::deleteWallet(targetId)
                : (kind == Kind::IncomeSource ? FinanceService::deleteIncomeSource(targetId)
                                              : FinanceService::deleteExpenseCategory(targetId));
        message = changed ? ("Deleted \"" + oldName + "\".") : "Could not delete item.";
        return InputStatus::Ok;
    }

    if (action == 1 && count >= FinanceService::ITEM_LIMIT) {
        message = "List is full.";
        return InputStatus::Ok;
    }

    while (true) {
        std::string name;
        status = Input::readLine("New name", name);
        if (status != InputStatus::Ok) return status;

        bool ok = false;
        if (action == 1) {
            ok = (kind == Kind::Wallet) ? FinanceService::addWallet(name)
               : (kind == Kind::IncomeSource ? FinanceService::addIncomeSource(name)
                                             : FinanceService::addExpenseCategory(name));
        } else {
            ok = (kind == Kind::Wallet) ? FinanceService::renameWallet(targetId, name)
               : (kind == Kind::IncomeSource ? FinanceService::renameIncomeSource(targetId, name)
                                             : FinanceService::renameExpenseCategory(targetId, name));
        }
        if (ok) {
            Sound::playClick();
            changed = true;
            message = std::string(action == 1 ? "Added \"" : "Renamed to \"") + name + "\".";
            return InputStatus::Ok;
        }
        Display::problem("Enter a unique ASCII name (1 to 80 characters).");
    }
}

} // namespace MasterDataView