#pragma once
#include "core/Date.h"
#include "core/Currency.h"

// categoryId == NULL_ID means an overall monthly expense budget.
struct SpendingBudget {
    Date month;
    int categoryId = -1;
    Currency limit;
};
