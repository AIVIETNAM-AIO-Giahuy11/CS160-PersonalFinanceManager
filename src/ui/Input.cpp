#include "ui/Input.h"
#include "data/data.h"
#include "service/FinanceService.h"
#include "ui/Display.h"
#include "ui/Format.h"
#include "ui/Sound.h"
#include "ui/miniaudio.h"
#include <climits>
#include <iostream>
#include <sstream>

// Strict integer parser: rejects trailing characters and checks overflow before multiplying (Topic 5).
static bool parseIntStrict(const std::string& raw, int& result) {
    std::string text = FinanceService::trimText(raw);
    if (text.empty()) return false;

    size_t pos = 0;
    bool negative = (text[0] == '-');
    if (negative || text[0] == '+') ++pos;
    if (pos >= text.size()) return false;

    long long value = 0;
    long long limit = negative ? (-static_cast<long long>(INT_MIN)) : static_cast<long long>(INT_MAX);
    for (; pos < text.size(); ++pos) {
        if (text[pos] < '0' || text[pos] > '9') return false;
        int digit = text[pos] - '0';
        if (value > (limit - digit) / 10) return false;
        value = value * 10 + digit;
    }
    result = static_cast<int>(negative ? -value : value);
    return true;
}

// Parse Date using istringstream and require full token consumption (Topic 8).
static bool parseDateStrict(const std::string& text, Date& out) {
    std::istringstream ss(text);
    Date parsed;
    char extra = '\0';
    if (!(ss >> parsed) || (ss >> extra)) return false;
    out = parsed;
    return true;
}

// Parse Currency using istringstream and require full token consumption (Topic 8).
static bool parseAmountStrict(const std::string& text, Currency& out) {
    std::istringstream ss(text);
    Currency parsed;
    char extra = '\0';
    if (!(ss >> parsed) || (ss >> extra)) return false;
    out = parsed;
    return true;
}

namespace Input {

InputStatus readLine(const std::string& label, std::string& out) {
    std::cout << "  " << label << Format::colorize(" > ", ColorRole::Accent) << std::flush;
    std::string raw;
    if (!std::getline(std::cin, raw)) return InputStatus::Eof;
    std::string cleaned = FinanceService::trimText(raw);
    if (cleaned == "/cancel") {
        Sound::playClick();
        return InputStatus::Cancel;
    }
    out = cleaned;
    return InputStatus::Ok;
}

InputStatus readInt(const std::string& label, int low, int high, int& out) {
    while (true) {
        std::string text;
        InputStatus status = readLine(label, text);
        if (status != InputStatus::Ok) return status;

        int value = 0;
        if (parseIntStrict(text, value) && value >= low && value <= high) {
            out = value;
            Sound::playClick();
            return InputStatus::Ok;
        }
        Display::problem("Enter a whole number from " + std::to_string(low)
                         + " to " + std::to_string(high) + ".");
    }
}

InputStatus readDate(const std::string& label, bool optional, const Date& fallback,
                     const Date& earliest, Date& out) {
    std::string hint = optional
        ? " [Enter = no end date]"
        : " [Enter = " + fallback.toPaddedString() + "]";
    std::string prompt = label + " (dd-mm-yyyy)" + hint;

    while (true) {
        std::string text;
        InputStatus status = readLine(prompt, text);
        if (status != InputStatus::Ok) return status;

        Date parsed;
        if (text.empty()) {
            parsed = optional ? Date(31, 12, Date::MAX_YEAR) : fallback;
        } else if (!parseDateStrict(text, parsed)) {
            Display::problem("Enter a valid date in dd-mm-yyyy format (e.g. 04-12-2026).");
            continue;
        }

        if (parsed < earliest) {
            Display::problem("Date must be on or after " + earliest.toPaddedString() + ".");
            continue;
        }
        out = parsed;
        Sound::playClick();
        return InputStatus::Ok;
    }
}

InputStatus readAmount(const std::string& label, Currency& out) {
    while (true) {
        std::string text;
        InputStatus status = readLine(label, text);
        if (status != InputStatus::Ok) return status;

        Currency value;
        if (!parseAmountStrict(text, value)) {
            Display::problem("Invalid amount. Examples: 50000, 500.000, 50k, 2m.");
            continue;
        }
        if (value <= Currency(0)) {
            Display::problem("Amount must be greater than 0 VND.");
            continue;
        }
        out = value;
        Sound::playClick();
        return InputStatus::Ok;
    }
}

InputStatus readDescription(const std::string& label, std::string& out) {
    while (true) {
        std::string text;
        InputStatus status = readLine(label, text);
        if (status != InputStatus::Ok) return status;
        if (FinanceService::isValidDescription(text)) {
            out = text;
            Sound::playClick();
            return InputStatus::Ok;
        }
        Display::problem("Use printable ASCII up to "
                         + std::to_string(FinanceService::DESCRIPTION_LIMIT) + " characters.");
    }
}

InputStatus pause(const std::string& label) {
    std::string ignored;
    Sound::playClick();
    return readLine(label, ignored);
}

InputStatus chooseWallet(const std::string& label, bool allowAll, int& outId) {
    Display::section(label);
    if (allowAll) Display::notice("0. All wallets");
    Display::walletList(Data::wallet);

    int low = allowAll ? 0 : 1;
    int choice = 0;
    InputStatus status = readInt("Wallet number", low, Data::wallet.size(), choice);
    if (status != InputStatus::Ok) return status;

    outId = (choice == 0) ? NULL_ID : Data::wallet.atIndex(static_cast<size_t>(choice - 1)).Id();
    return InputStatus::Ok;
}

InputStatus chooseIncomeSource(const std::string& label, int& outId) {
    Display::section(label);
    Display::incomeSourceList(Data::incomeSource);
    int choice = 0;
    InputStatus status = readInt("Source number", 1, Data::incomeSource.size(), choice);
    if (status != InputStatus::Ok) return status;
    outId = Data::incomeSource.atIndex(static_cast<size_t>(choice - 1)).Id();
    return InputStatus::Ok;
}

InputStatus chooseExpenseCategory(const std::string& label, int& outId) {
    Display::section(label);
    Display::expenseCategoryList(Data::expenseCategory);
    int choice = 0;
    InputStatus status = readInt("Category number", 1, Data::expenseCategory.size(), choice);
    if (status != InputStatus::Ok) return status;
    outId = Data::expenseCategory.atIndex(static_cast<size_t>(choice - 1)).Id();
    return InputStatus::Ok;
}

} // namespace Input