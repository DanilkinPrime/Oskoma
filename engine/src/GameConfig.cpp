#include "oskoma/GameConfig.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>

namespace oskoma {

bool GameConfig::Load(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    try {
        const auto json = nlohmann::json::parse(file);
        GameConfig loaded;
        loaded.title = json.value("title", loaded.title);
        loaded.width = std::clamp(json.value("width", loaded.width), 320, 7680);
        loaded.height = std::clamp(json.value("height", loaded.height), 240, 4320);
        loaded.fullscreen = json.value("fullscreen", loaded.fullscreen);
        loaded.escapeQuits = json.value("escapeQuits", loaded.escapeQuits);
        loaded.startScene = json.value("startScene", loaded.startScene);
        *this = loaded;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool GameConfig::Save(const std::filesystem::path& path) const {
    const nlohmann::ordered_json json = {
        {"title", title}, {"width", width}, {"height", height}, {"fullscreen", fullscreen},
        {"escapeQuits", escapeQuits}, {"startScene", startScene}};
    std::ofstream file(path, std::ios::binary);
    file << json.dump(2, ' ', false, nlohmann::ordered_json::error_handler_t::replace) << '\n';
    file.close();
    return static_cast<bool>(file);
}

} // namespace oskoma
