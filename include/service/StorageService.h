#pragma once
#include <string>

namespace StorageService {

enum class LoadStatus {
    Loaded,
    Missing,
    LoadError
};

// Load ledger data from a binary file into Data::* containers (atomic on failure).
LoadStatus deserializeData(const std::string& path, std::string& error);

// Save all Data::* containers to a binary file using a temporary file first.
bool serializeData(const std::string& path, std::string& error);

} // namespace StorageService