#include "core/Date.h"
#include "data/data.h"
#include "service/FinanceService.h"
#include "service/RecurringService.h"
#include "service/StorageService.h"
#include "ui/DashboardView.h"
#include "ui/Display.h"
#include "ui/Input.h"
#include "ui/MasterDataView.h"
#include "ui/RecurringView.h"
#include "ui/ReportView.h"
#include "ui/Terminal.h"
#include "ui/TransactionView.h"
#include "ui/Sound.h"
#include "ui/miniaudio.h"
#include <iostream>
#include <string>

static const std::string DATA_PATH = "PFM.dat";

// Retry loop so a transient disk error never silently drops in-memory changes.
static bool saveChanges() {
    std::string error;
    while (!StorageService::serializeData(DATA_PATH, error)) {
        Display::problem(error);
        int retry = 0;
        InputStatus s = Input::readInt("[1] Retry save   [0] Exit without saving", 0, 1, retry);
        if (s != InputStatus::Ok || retry == 0) return false;
    }
    return true;
}

int main() {
    Terminal::start();
    Sound::start("assets/click.mp3", "assets/error.mp3");
    std::string message;
    std::string error;

    // 1. Load saved binary data on startup (Session Persistence).
    StorageService::LoadStatus loadStatus = StorageService::deserializeData(DATA_PATH, error);
    if (loadStatus == StorageService::LoadStatus::LoadError) {
        Display::problem(error);
        Terminal::finish();
        return 1;
    }
    if (loadStatus == StorageService::LoadStatus::Missing) {
        FinanceService::seedDefaultMasterData();
        message = "Welcome! Default wallets and categories created.";
    }

    // 2. Apply due recurring transactions for the current month without duplicates.
    int posted = RecurringService::syncForCurrentMonth(Date::today());
    if (posted < 0) {
        Display::problem("Could not sync recurring transactions (limit reached).");
        Terminal::finish();
        return 1;
    }
    if (posted > 0) {
        message = "Auto-posted recurring transactions this month: " + std::to_string(posted) + ".";
    }
    if ((loadStatus == StorageService::LoadStatus::Missing || posted > 0) && !saveChanges()) {
        Terminal::finish();
        return 1;
    }

    // 3. Main loop: every completed action returns to the Dashboard (UI Requirement).
    while (true) {
        int choice = 0;
        InputStatus navStatus = DashboardView::show(message, choice);
        if (navStatus == InputStatus::Eof) break;
        if (navStatus == InputStatus::Cancel) continue;

        message.clear();
        bool changed = false;
        InputStatus actionStatus = InputStatus::Ok;

        if (choice == 0) break;
        else if (choice == 1) actionStatus = TransactionView::recordTransaction(changed, message);
        else if (choice == 2) actionStatus = TransactionView::showHistory(changed, message);
        else if (choice == 3) actionStatus = RecurringView::show(changed, message);
        else if (choice == 4) actionStatus = MasterDataView::show(MasterDataView::Kind::Wallet, changed, message);
        else if (choice == 5) actionStatus = MasterDataView::show(MasterDataView::Kind::IncomeSource, changed, message);
        else if (choice == 6) actionStatus = MasterDataView::show(MasterDataView::Kind::ExpenseCategory, changed, message);
        else if (choice == 7) actionStatus = ReportView::show(changed, message);

        if (actionStatus == InputStatus::Eof) break;
        if (actionStatus == InputStatus::Cancel && message.empty()) {
            message = "Returned to dashboard.";
        }
        if (changed && !saveChanges()) {
            Data::clearAll();
            Terminal::finish();
            return 1;
        }
    }

    Data::clearAll();
    std::cout << "\nGoodbye!\n";
    Sound::finish();
    Terminal::finish();
    return 0;
}
