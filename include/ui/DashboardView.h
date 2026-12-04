#pragma once
#include "ui/Input.h"
#include <string>

namespace DashboardView {

// Render the main financial overview and read the user's menu choice (0-7).
InputStatus show(const std::string& message, int& outChoice);

} // namespace DashboardView