#pragma once
#include "ui/Input.h"
#include <string>

namespace MasterDataView {

enum class Kind {
    Wallet,
    IncomeSource,
    ExpenseCategory
};

InputStatus show(Kind kind, bool& changed, std::string& message);

} // namespace MasterDataView