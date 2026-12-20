#pragma once

#include <functional>
#include <string>

namespace retrou {
enum class N64MigrationState { Absent, Pending, Unavailable };
enum class N64MigrationResult { Absent, Complete, Pending, Cancelled };

N64MigrationState n64MigrationState(const std::string &mount);

// Return false from progress to cancel at the next safe checkpoint.
using MigrationProgress = std::function<bool(const std::string &message)>;
N64MigrationResult migrateN64Data(const std::string &mount, const MigrationProgress &progress,
                                  std::string &message);
bool migrateHistoricalLogs(const std::string &mount, const MigrationProgress &progress,
                           std::string &message);
}
