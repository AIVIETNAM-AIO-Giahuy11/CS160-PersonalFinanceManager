cmake_minimum_required(VERSION 3.16)
project(CS160_PersonalFinanceManager LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(pfm
    src/main.cpp
    src/core/Currency.cpp
    src/core/Date.cpp
    src/data/data.cpp
    src/manager/WalletManager.cpp
    src/manager/IncomeSourceManager.cpp
    src/manager/ExpenseCategoryManager.cpp
    src/stat/handler.cpp
    src/service/FinanceService.cpp
    src/service/ReportService.cpp
    src/service/StatisticService.cpp
    src/service/RecurringService.cpp
    src/service/StorageService.cpp
    src/ui/Terminal.cpp
    src/ui/Format.cpp
    src/ui/Display.cpp
    src/ui/Input.cpp
    src/ui/DashboardView.cpp
    src/ui/MasterDataView.cpp
    src/ui/TransactionView.cpp
    src/ui/RecurringView.cpp
    src/ui/ReportView.cpp
)

target_include_directories(pfm PRIVATE include)

if(MSVC)
    target_compile_options(pfm PRIVATE /W4)
else()
    target_compile_options(pfm PRIVATE -Wall -Wextra -pedantic)
endif()

add_library(pfm_sound STATIC src/ui/Sound.cpp)
target_include_directories(pfm_sound PRIVATE include)
target_link_libraries(pfm PRIVATE pfm_sound)

if(APPLE)
    target_link_libraries(pfm_sound PRIVATE
        "-framework CoreAudio" "-framework AudioToolbox" "-framework CoreFoundation")
elseif(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(pfm_sound PRIVATE Threads::Threads ${CMAKE_DL_LIBS} m)
endif()