#include "SaveLoadSystem.h"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string_view>
#include <unordered_set>
#include "AreaAttack.h"
#include "Field.h"
#include "Healing.h"
#include "RangedAttack.h"
#include "RobotFactory.h"
#include "Teleportation.h"

namespace {
std::string trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return std::string(text.substr(first, last - first + 1));
}

bool hasExtraTokens(std::istringstream& stream) {
    std::string extra;
    return static_cast<bool>(stream >> extra);
}

bool readNextLine(std::ifstream& in, std::string& outLine) {
    while (std::getline(in, outLine)) {
        outLine = trim(outLine);
        if (!outLine.empty()) return true;
    }
    return false;
}

bool isValidItemId(std::string_view id) {
    return id == "health_pack" || id == "energy_battery" || id == "attack_booster";
}

bool writeStatusTokens(std::ostream& out, const SavedStatusData& s) {
    out << s.typeId;
    if (s.typeId == "slowness" || s.typeId == "overload" || s.typeId == "shield") {
        out << ' ' << s.param1;
        return true;
    }
    if (s.typeId == "burning" || s.typeId == "attack_boost") {
        out << ' ' << s.param1 << ' ' << s.param2;
        return true;
    }
    if (s.typeId == "item_pickup") {
        out << ' ' << s.itemTypeId;
        return true;
    }
    return false;
}

bool parseStatusTokens(std::istringstream& stream, SavedStatusData& s) {
    if (!(stream >> s.typeId)) return false;
    if (s.typeId == "slowness" || s.typeId == "overload" || s.typeId == "shield") {
        return static_cast<bool>(stream >> s.param1);
    }
    if (s.typeId == "burning" || s.typeId == "attack_boost") {
        return static_cast<bool>(stream >> s.param1 >> s.param2);
    }
    if (s.typeId == "item_pickup") {
        return static_cast<bool>(stream >> s.itemTypeId);
    }
    return false;
}

std::optional<std::string> validateStatus(const SavedStatusData& s, bool allowItemPickup) {
    if (s.typeId == "slowness" || s.typeId == "overload" || s.typeId == "shield") {
        if (s.param1 < 1) return "Status '" + s.typeId + "' has non-positive parameter.";
        return std::nullopt;
    }
    if (s.typeId == "burning" || s.typeId == "attack_boost") {
        if (s.param1 < 1 || s.param2 < 1) {
            return "Status '" + s.typeId + "' has non-positive parameters.";
        }
        return std::nullopt;
    }
    if (s.typeId == "item_pickup") {
        if (!allowItemPickup) return "Status 'item_pickup' is not valid on a robot.";
        if (!isValidItemId(s.itemTypeId)) return "Invalid item type in 'item_pickup' status.";
        return std::nullopt;
    }
    return "Unknown status type '" + s.typeId + "'.";
}

std::optional<std::string> validateAbility(const SavedAbilityData& a) {
    if (a.typeId == "area_attack") {
        if (a.upgradeParam < 1) return "Invalid AreaAttack radius.";
        return std::nullopt;
    }
    if (a.typeId == "ranged_attack") {
        if (a.upgradeParam < RangedAttack::InitialDamage) return "Invalid RangedAttack damage.";
        return std::nullopt;
    }
    if (a.typeId == "healing") {
        if (a.upgradeParam < Healing::InitialHealing) return "Invalid Healing amount.";
        return std::nullopt;
    }
    if (a.typeId == "teleportation") {
        if (a.upgradeParam < Teleportation::MinEnergyCost ||
            a.upgradeParam > Teleportation::InitialEnergyCost) {
            return "Invalid Teleportation energy cost.";
        }
        return std::nullopt;
    }
    return "Unknown ability type '" + a.typeId + "'.";
}

LoadResult loadFail(std::string reason) {
    return LoadResult{false, std::nullopt, std::move(reason)};
}
}

std::optional<std::string> SaveLoadSystem::validate(const GameSaveData& data) {
    if (data.formatVersion != 1) {
        return "Unsupported save format version.";
    }
    if (data.modeId != "fixed" && data.modeId != "random" && data.modeId != "endless") {
        return "Unknown game mode '" + data.modeId + "'.";
    }
    if (data.currentLevel < 1) {
        return "Invalid current level.";
    }
    if (data.modeId == "random") {
        if (data.totalLevels < 1 || data.currentLevel > data.totalLevels) {
            return "Current level exceeds total levels for random mode.";
        }
    }
    if (data.modeId == "fixed" && data.levelsFilePath.empty()) {
        return "Missing levels file path for fixed mode.";
    }
    if ((data.activeModifiersMask & ~AllModifiersMask) != 0) {
        return "Invalid difficulty modifiers bitmask.";
    }
    if (data.turnNumber < 1 || data.maxMoves < 1 ||
        data.movesLeft < 0 || data.movesLeft > data.maxMoves ||
        data.lastRewardedRank < 1) {
        return "Invalid turn or movement metadata.";
    }
    if (data.width < Field::MIN_SIZE || data.width > Field::MAX_SIZE ||
        data.height < Field::MIN_SIZE || data.height > Field::MAX_SIZE) {
        return "Field dimensions are out of allowed bounds.";
    }
    const std::size_t expectedCells =
        static_cast<std::size_t>(data.width) * static_cast<std::size_t>(data.height);
    if (data.cells.size() != expectedCells) {
        return "Cell count does not match field dimensions.";
    }

    Field probe(data.width, data.height);
    for (int y = 0; y < data.height; ++y) {
        for (int x = 0; x < data.width; ++x) {
            const std::size_t idx =
                static_cast<std::size_t>(y) * static_cast<std::size_t>(data.width) +
                static_cast<std::size_t>(x);
            const SavedCellData& cell = data.cells[idx];
            if (cell.moveCost < 1) {
                return "Cell has invalid move cost.";
            }
            for (const SavedStatusData& status : cell.statuses) {
                if (auto err = validateStatus(status, true)) return err;
            }
            probe.getCell({x, y}).setWalkable(cell.walkable);
            probe.getCell({x, y}).setMoveCost(cell.moveCost);
        }
    }

    for (const SavedFactoryData& fd : data.factories) {
        if (fd.spawnInterval < 1 || fd.turnsUntilSpawn < 1 ||
            fd.turnsUntilSpawn > fd.spawnInterval) {
            return "Factory has invalid spawn timer.";
        }
        if (!probe.addFactory(std::make_unique<RobotFactory>(
                fd.topLeft, fd.spawnInterval, fd.turnsUntilSpawn))) {
            return "Factory placement is out of bounds or overlapping.";
        }
    }

    int playerCount = 0;
    std::vector<Point> occupied;
    occupied.reserve(data.robots.size());

    for (const SavedRobotData& rd : data.robots) {
        if (!probe.isWalkable(rd.position)) {
            return "Robot placed on non-walkable or out-of-bounds cell.";
        }
        for (const Point& used : occupied) {
            if (used == rd.position) {
                return "Multiple robots occupy the same cell.";
            }
        }
        occupied.push_back(rd.position);

        const RobotRawState& st = rd.rawState;
        if (!std::isfinite(st.maxHp) || !std::isfinite(st.baseAttack) ||
            !std::isfinite(st.maxEnergy) || !std::isfinite(st.speed) ||
            !std::isfinite(st.viewRadius)) {
            return "Robot has non-finite numeric stats.";
        }
        if (st.maxHp < 1.0 || st.baseAttack < 1.0 || st.maxEnergy < 0.0 ||
            st.speed < 1.0 || st.viewRadius < 1.0) {
            return "Robot has out-of-range base stats.";
        }
        const int roundedMaxHp = static_cast<int>(std::round(st.maxHp));
        const int roundedMaxEnergy = static_cast<int>(std::round(st.maxEnergy));
        if (st.hp < 1 || st.hp > roundedMaxHp) {
            return "Robot HP is out of valid range.";
        }
        if (st.energy < 0 || st.energy > roundedMaxEnergy) {
            return "Robot energy is out of valid range.";
        }
        if (st.rank < 1 || st.expToNextRank < 1 || st.exp < 0 || st.exp >= st.expToNextRank) {
            return "Robot rank or experience is invalid.";
        }

        std::unordered_set<std::string> seenAbilities;
        for (const SavedAbilityData& ad : rd.abilities) {
            if (auto err = validateAbility(ad)) return err;
            if (st.isPlayer && !seenAbilities.insert(ad.typeId).second) {
                return "Player has duplicate ability '" + ad.typeId + "'.";
            }
        }

        if (st.isPlayer) {
            ++playerCount;
            if (data.lastRewardedRank > st.rank) {
                return "lastRewardedRank exceeds player rank.";
            }
            if (rd.inventoryItems.size() > rd.inventoryCapacity) {
                return "Player inventory exceeds capacity.";
            }
            for (const std::string& itemId : rd.inventoryItems) {
                if (!isValidItemId(itemId)) {
                    return "Unknown item '" + itemId + "' in player inventory.";
                }
            }
        }

        for (const SavedStatusData& status : rd.statuses) {
            if (auto err = validateStatus(status, false)) return err;
        }
    }

    if (playerCount != 1) {
        return "Save file must contain exactly one alive player robot.";
    }

    return std::nullopt;
}

SaveResult SaveLoadSystem::save(const GameSaveData& data, const std::filesystem::path& path) {
    if (auto err = validate(data)) {
        return SaveResult{false, "Refusing to save invalid state: " + *err};
    }

    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return SaveResult{false, "Cannot create save directory: " + ec.message()};
        }
    }

    std::filesystem::path tmpPath = path;
    tmpPath += ".tmp";

    {
        std::ofstream out(tmpPath, std::ios::trunc);
        if (!out.is_open()) {
            return SaveResult{false, "Cannot open save file for writing: " + tmpPath.string()};
        }

        out << std::setprecision(17);
        out << "ROBOGAME_SAVE " << data.formatVersion << '\n';
        out << "MODE " << data.modeId << ' ' << data.totalLevels << '\n';
        out << "LEVELS_FILE " << (data.levelsFilePath.empty() ? "-" : data.levelsFilePath) << '\n';
        out << "DIFFICULTY " << DifficultySystem::difficultyId(data.difficulty) << ' '
            << static_cast<int>(data.activeModifiersMask) << ' '
            << (data.abilityUsedThisTurn ? 1 : 0) << '\n';
        out << "META " << data.currentLevel << ' ' << data.turnNumber << ' '
            << data.movesLeft << ' ' << data.maxMoves << ' '
            << data.lastRewardedRank << ' ' << (data.showStatusCells ? 1 : 0) << '\n';
        out << "FIELD " << data.width << ' ' << data.height << '\n';
        out << "CELLS\n";
        for (const SavedCellData& cell : data.cells) {
            out << (cell.walkable ? 1 : 0) << ' ' << cell.moveCost << ' '
                << (cell.discovered ? 1 : 0) << ' ' << cell.statuses.size();
            for (const SavedStatusData& status : cell.statuses) {
                out << ' ';
                writeStatusTokens(out, status);
            }
            out << '\n';
        }

        out << "FACTORIES " << data.factories.size() << '\n';
        for (const SavedFactoryData& fd : data.factories) {
            out << fd.topLeft.x << ' ' << fd.topLeft.y << ' '
                << fd.spawnInterval << ' ' << fd.turnsUntilSpawn << '\n';
        }

        out << "ROBOTS " << data.robots.size() << '\n';
        for (const SavedRobotData& rd : data.robots) {
            const RobotRawState& st = rd.rawState;
            out << "ROBOT " << (st.isPlayer ? "player" : "enemy") << ' '
                << rd.position.x << ' ' << rd.position.y << ' '
                << st.hp << ' ' << st.maxHp << ' ' << st.baseAttack << ' '
                << st.energy << ' ' << st.maxEnergy << ' '
                << st.exp << ' ' << st.expToNextRank << ' ' << st.rank << ' '
                << st.speed << ' ' << st.viewRadius << '\n';

            out << "ABILITIES " << rd.abilities.size() << '\n';
            for (const SavedAbilityData& ad : rd.abilities) {
                out << ad.typeId << ' ' << ad.upgradeParam << '\n';
            }

            out << "INVENTORY " << rd.inventoryCapacity << ' ' << rd.inventoryItems.size() << '\n';
            for (const std::string& item : rd.inventoryItems) {
                out << item << '\n';
            }

            out << "STATUSES " << rd.statuses.size() << '\n';
            for (const SavedStatusData& status : rd.statuses) {
                writeStatusTokens(out, status);
                out << '\n';
            }
            out << "END_ROBOT\n";
        }

        out << "END_SAVE\n";
        out.flush();
        if (!out.good()) {
            out.close();
            std::filesystem::remove(tmpPath, ec);
            return SaveResult{false, "I/O error while writing save file."};
        }
    }

    std::filesystem::rename(tmpPath, path, ec);
    if (ec) {
        std::error_code removeEc;
        std::filesystem::remove(path, removeEc);
        ec.clear();
        std::filesystem::rename(tmpPath, path, ec);
        if (ec) {
            std::filesystem::remove(tmpPath, removeEc);
            return SaveResult{false, "Failed to finalize save file: " + ec.message()};
        }
    }

    return SaveResult{true, {}};
}

LoadResult SaveLoadSystem::load(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return loadFail("Save file not found: " + path.string());
    }

    GameSaveData data;
    std::string line;

    // 1. Header
    if (!readNextLine(in, line)) return loadFail("Save file is empty.");
    {
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag >> data.formatVersion) || tag != "ROBOGAME_SAVE" || hasExtraTokens(ss)) {
            return loadFail("Invalid save file header.");
        }
    }

    // 2. MODE
    if (!readNextLine(in, line)) return loadFail("Missing MODE line.");
    {
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag >> data.modeId >> data.totalLevels) || tag != "MODE" || hasExtraTokens(ss)) {
            return loadFail("Invalid MODE line.");
        }
    }

    // 3. LEVELS_FILE
    if (!readNextLine(in, line)) return loadFail("Missing LEVELS_FILE line.");
    {
        constexpr std::string_view prefix = "LEVELS_FILE ";
        if (line.size() <= prefix.size() || std::string_view(line).substr(0, prefix.size()) != prefix) {
            return loadFail("Invalid LEVELS_FILE line.");
        }
        const std::string value = trim(std::string_view(line).substr(prefix.size()));
        data.levelsFilePath = (value == "-") ? std::string{} : value;
    }

    // 4. DIFFICULTY
    if (!readNextLine(in, line)) return loadFail("Missing DIFFICULTY line.");
    {
        std::istringstream ss(line);
        std::string tag;
        std::string diffId;
        int maskInt = -1;
        int abilityUsedInt = -1;
        if (!(ss >> tag >> diffId >> maskInt >> abilityUsedInt) ||
            tag != "DIFFICULTY" || maskInt < 0 || maskInt > 255 ||
            (abilityUsedInt != 0 && abilityUsedInt != 1) || hasExtraTokens(ss)) {
            return loadFail("Invalid DIFFICULTY line.");
        }
        const auto parsedDiff = DifficultySystem::parseDifficultyId(diffId);
        if (!parsedDiff.has_value()) {
            return loadFail("Unknown difficulty '" + diffId + "' in save file.");
        }
        data.difficulty = *parsedDiff;
        data.activeModifiersMask = static_cast<std::uint8_t>(maskInt);
        data.abilityUsedThisTurn = (abilityUsedInt == 1);
    }

    // 5. META
    if (!readNextLine(in, line)) return loadFail("Missing META line.");
    {
        std::istringstream ss(line);
        std::string tag;
        int showStatusesInt = -1;
        if (!(ss >> tag >> data.currentLevel >> data.turnNumber >> data.movesLeft >>
              data.maxMoves >> data.lastRewardedRank >> showStatusesInt) ||
            tag != "META" || (showStatusesInt != 0 && showStatusesInt != 1) || hasExtraTokens(ss)) {
            return loadFail("Invalid META line.");
        }
        data.showStatusCells = (showStatusesInt == 1);
    }

    // 6. FIELD
    if (!readNextLine(in, line)) return loadFail("Missing FIELD line.");
    {
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag >> data.width >> data.height) || tag != "FIELD" || hasExtraTokens(ss)) {
            return loadFail("Invalid FIELD line.");
        }
        if (data.width < Field::MIN_SIZE || data.width > Field::MAX_SIZE ||
            data.height < Field::MIN_SIZE || data.height > Field::MAX_SIZE) {
            return loadFail("Field dimensions out of bounds.");
        }
    }

    // 7. CELLS
    if (!readNextLine(in, line) || line != "CELLS") {
        return loadFail("Missing CELLS section.");
    }
    const std::size_t cellCount =
        static_cast<std::size_t>(data.width) * static_cast<std::size_t>(data.height);
    data.cells.reserve(cellCount);
    for (std::size_t i = 0; i < cellCount; ++i) {
        if (!readNextLine(in, line)) return loadFail("Unexpected end of file in CELLS section.");
        std::istringstream ss(line);
        int walkableInt = -1;
        int moveCost = 0;
        int discoveredInt = -1;
        std::size_t statusCount = 0;
        if (!(ss >> walkableInt >> moveCost >> discoveredInt >> statusCount) ||
            (walkableInt != 0 && walkableInt != 1) ||
            (discoveredInt != 0 && discoveredInt != 1) ||
            statusCount > 32) {
            return loadFail("Corrupted cell entry in CELLS section.");
        }
        SavedCellData cell;
        cell.walkable = (walkableInt == 1);
        cell.moveCost = moveCost;
        cell.discovered = (discoveredInt == 1);
        cell.statuses.reserve(statusCount);
        for (std::size_t s = 0; s < statusCount; ++s) {
            SavedStatusData status;
            if (!parseStatusTokens(ss, status)) {
                return loadFail("Corrupted cell status in CELLS section.");
            }
            cell.statuses.push_back(std::move(status));
        }
        if (hasExtraTokens(ss)) {
            return loadFail("Unexpected extra data on cell line.");
        }
        data.cells.push_back(std::move(cell));
    }

    // 8. FACTORIES
    if (!readNextLine(in, line)) return loadFail("Missing FACTORIES section.");
    std::size_t factoryCount = 0;
    {
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag >> factoryCount) || tag != "FACTORIES" ||
            factoryCount > 100 || hasExtraTokens(ss)) {
            return loadFail("Invalid FACTORIES header.");
        }
    }
    data.factories.reserve(factoryCount);
    for (std::size_t i = 0; i < factoryCount; ++i) {
        if (!readNextLine(in, line)) return loadFail("Unexpected end of file in FACTORIES section.");
        std::istringstream ss(line);
        SavedFactoryData fd;
        if (!(ss >> fd.topLeft.x >> fd.topLeft.y >> fd.spawnInterval >> fd.turnsUntilSpawn) ||
            hasExtraTokens(ss)) {
            return loadFail("Corrupted factory entry.");
        }
        data.factories.push_back(fd);
    }

    // 9. ROBOTS
    if (!readNextLine(in, line)) return loadFail("Missing ROBOTS section.");
    std::size_t robotCount = 0;
    {
        std::istringstream ss(line);
        std::string tag;
        if (!(ss >> tag >> robotCount) || tag != "ROBOTS" ||
            robotCount == 0 || robotCount > 500 || hasExtraTokens(ss)) {
            return loadFail("Invalid ROBOTS header.");
        }
    }
    data.robots.reserve(robotCount);
    for (std::size_t i = 0; i < robotCount; ++i) {
        if (!readNextLine(in, line)) return loadFail("Unexpected end of file in ROBOTS section.");
        SavedRobotData rd;
        {
            std::istringstream ss(line);
            std::string tag;
            std::string role;
            RobotRawState& st = rd.rawState;
            if (!(ss >> tag >> role >> rd.position.x >> rd.position.y >>
                  st.hp >> st.maxHp >> st.baseAttack >>
                  st.energy >> st.maxEnergy >>
                  st.exp >> st.expToNextRank >> st.rank >>
                  st.speed >> st.viewRadius) ||
                tag != "ROBOT" || (role != "player" && role != "enemy") || hasExtraTokens(ss)) {
                return loadFail("Corrupted ROBOT header.");
            }
            st.isPlayer = (role == "player");
        }

        if (!readNextLine(in, line)) return loadFail("Missing ABILITIES section for robot.");
        std::size_t abilityCount = 0;
        {
            std::istringstream ss(line);
            std::string tag;
            if (!(ss >> tag >> abilityCount) || tag != "ABILITIES" ||
                abilityCount > 16 || hasExtraTokens(ss)) {
                return loadFail("Invalid ABILITIES header.");
            }
        }
        rd.abilities.reserve(abilityCount);
        for (std::size_t a = 0; a < abilityCount; ++a) {
            if (!readNextLine(in, line)) return loadFail("Unexpected end of file in ABILITIES.");
            std::istringstream ss(line);
            SavedAbilityData ad;
            if (!(ss >> ad.typeId >> ad.upgradeParam) || hasExtraTokens(ss)) {
                return loadFail("Corrupted ability entry.");
            }
            rd.abilities.push_back(std::move(ad));
        }

        if (!readNextLine(in, line)) return loadFail("Missing INVENTORY section for robot.");
        std::size_t itemCount = 0;
        {
            std::istringstream ss(line);
            std::string tag;
            if (!(ss >> tag >> rd.inventoryCapacity >> itemCount) || tag != "INVENTORY" ||
                rd.inventoryCapacity > 64 || itemCount > 64 || hasExtraTokens(ss)) {
                return loadFail("Invalid INVENTORY header.");
            }
        }
        rd.inventoryItems.reserve(itemCount);
        for (std::size_t it = 0; it < itemCount; ++it) {
            if (!readNextLine(in, line)) return loadFail("Unexpected end of file in INVENTORY.");
            std::istringstream ss(line);
            std::string itemId;
            if (!(ss >> itemId) || hasExtraTokens(ss)) {
                return loadFail("Corrupted inventory item entry.");
            }
            rd.inventoryItems.push_back(std::move(itemId));
        }

        if (!readNextLine(in, line)) return loadFail("Missing STATUSES section for robot.");
        std::size_t statusCount = 0;
        {
            std::istringstream ss(line);
            std::string tag;
            if (!(ss >> tag >> statusCount) || tag != "STATUSES" ||
                statusCount > 64 || hasExtraTokens(ss)) {
                return loadFail("Invalid STATUSES header.");
            }
        }
        rd.statuses.reserve(statusCount);
        for (std::size_t s = 0; s < statusCount; ++s) {
            if (!readNextLine(in, line)) return loadFail("Unexpected end of file in STATUSES.");
            std::istringstream ss(line);
            SavedStatusData status;
            if (!parseStatusTokens(ss, status) || hasExtraTokens(ss)) {
                return loadFail("Corrupted robot status entry.");
            }
            rd.statuses.push_back(std::move(status));
        }

        if (!readNextLine(in, line) || line != "END_ROBOT") {
            return loadFail("Missing END_ROBOT marker.");
        }
        data.robots.push_back(std::move(rd));
    }

    if (!readNextLine(in, line) || line != "END_SAVE") {
        return loadFail("Missing END_SAVE marker.");
    }
    if (readNextLine(in, line)) {
        return loadFail("Unexpected trailing data after END_SAVE.");
    }

    if (auto err = validate(data)) {
        return loadFail("Invalid save data: " + *err);
    }

    return LoadResult{true, std::move(data), {}};
}
