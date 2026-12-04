#pragma once
#include "core/DataContainer.h"
#include "domain/general.h"
#include <string>

namespace Display {

void title(const std::string& name);
void section(const std::string& name);
void notice(const std::string& msg);
void problem(const std::string& msg);

// Print numbered lists for each master-data container (no templates needed).
void walletList(const DataContainer<Wallet>& list);
void incomeSourceList(const DataContainer<IncomeSource>& list);
void expenseCategoryList(const DataContainer<ExpenseCategory>& list);

} // namespace Display