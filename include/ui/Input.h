#pragma once
#include "core/Currency.h"
#include "core/DataContainer.h"
#include "core/Date.h"
#include "domain/general.h"
#include <string>

// Explicit outcome for keyboard reads (replaces throwing CancelInput / EndInput, Topic 2 & 5).
enum class InputStatus {
    Ok,
    Cancel,
    Eof
};

namespace Input {

InputStatus readLine(const std::string& label, std::string& out);
InputStatus readInt(const std::string& label, int low, int high, int& out);
InputStatus readDate(const std::string& label, bool optional, const Date& fallback,
                     const Date& earliest, Date& out);
InputStatus readAmount(const std::string& label, Currency& out);
InputStatus readDescription(const std::string& label, std::string& out);
InputStatus pause(const std::string& label = "Press Enter to return to dashboard");

// Pick a wallet / income source / expense category by 1-based row number and return its ID.
InputStatus chooseWallet(const std::string& label, bool allowAll, int& outId);
InputStatus chooseIncomeSource(const std::string& label, int& outId);
InputStatus chooseExpenseCategory(const std::string& label, int& outId);

} // namespace Input