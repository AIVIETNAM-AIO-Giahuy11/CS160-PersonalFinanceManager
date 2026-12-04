#include "data/data.h"
#include "service/StorageService.h"
#include <iostream>

namespace Data {

// Save all in-memory containers to SAVE_PATH using StorageService.
void serializeData() {
    std::string error;
    if (!StorageService::serializeData(SAVE_PATH, error)) {
        std::cerr << "Save error: " << error << '\n';
    }
}

// Load all containers from SAVE_PATH using StorageService.
void deserializeData() {
    std::string error;
    StorageService::LoadStatus status = StorageService::deserializeData(SAVE_PATH, error);
    if (status == StorageService::LoadStatus::LoadError) {
        std::cerr << "Load error: " << error << '\n';
    }
}

void saveIfAuto() {
    if (autoSave) {
        serializeData();
    }
}

} // namespace Data