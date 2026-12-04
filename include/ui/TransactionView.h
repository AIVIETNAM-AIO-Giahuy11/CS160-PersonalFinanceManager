#pragma once
#include "ui/Input.h"
#include <string>

namespace TransactionView {

InputStatus recordTransaction(bool& changed, std::string& message);
InputStatus showHistory(bool& changed, std::string& message);

} // namespace TransactionView