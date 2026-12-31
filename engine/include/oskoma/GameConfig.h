#pragma once
#include <filesystem>
#include <string>

namespace oskoma {

// Settings of the exported game, stored in assets/game.json.
struct GameConfig {
    std::string title = "Oskoma Game";
    int width = 1280;
    int height = 720;
    bool fullscreen = false;
    bool escapeQuits = true;
    std::string startScene = "main";

    bool Load(const std::filesystem::path& path);   // keeps defaults on failure
    bool Save(const std::filesystem::path& path) const;
};

} // namespace oskoma
