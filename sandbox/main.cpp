#include "Editor.h"

#include <filesystem>

int main(int, char** argv) {
    namespace fs = std::filesystem;
    // Edit the source assets when they are there, so saved scenes survive a
    // rebuild. A packaged build uses the copy next to the executable.
    std::error_code error;
    fs::path assets = OSKOMA_ASSET_SOURCE;
    if (!fs::is_directory(assets, error))
        assets = fs::absolute(fs::path(argv[0])).parent_path() / "assets";

    Editor editor(assets, fs::absolute(fs::path(argv[0])).parent_path() / "scripts");
    return editor.Run();
}
