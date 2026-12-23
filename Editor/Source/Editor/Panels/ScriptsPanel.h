#pragma once

#if defined(FRACTAL_CSHARP)

#include "Editor/UiLayer.h"
#include "Core/Scripting/CSharp/ScriptEngine.h"
#include "Core/Log.h"

#include <filesystem>
#include <cstdlib>

namespace Panels {

	inline void OpenInExternalEditor(const std::filesystem::path& file) {
		std::string path = file.string();
#if defined(FR_WINDOWS)
		std::string cmd = "start \"\" \"" + path + "\"";
#elif defined(__APPLE__)
		std::string cmd = "open \"" + path + "\"";
#else
		std::string cmd = "xdg-open \"" + path + "\" >/dev/null 2>&1 &";
#endif
		std::system(cmd.c_str());
	}

	// Script browser + the "Build & Reload Scripts" hot-reload button: rebuilds
	// Game/Scripts/GameScripts.csproj with `dotnet build` and, on success, tells
	// the running ScriptEngine to unload the old assembly and load the new one -
	// no editor restart needed. Existing CsScript components simply pick up the
	// new code the next time Play mode starts (their class names are re-resolved
	// against whatever GetScriptClassNames() now reports).
	inline void Scripts() {
		ImGui::Begin("Scripts", nullptr);
		{
			static std::string lastBuildOutput;
			static bool lastBuildOk = true;
			static bool buildInFlight = false;

			if (!fr::Scripting.IsAvailable()) {
				ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.2f, 1.0f), "C# scripting unavailable.");
				ImGui::TextWrapped("Check the console at startup - usually a missing .NET 8 runtime, "
					"or Game/ScriptCore hasn't been built yet.");
				ImGui::End();
				return;
			}

			if (ImGui::Button("Build && Reload Scripts")) {
				buildInFlight = true;
				lastBuildOk = fr::Scripting.BuildGameScripts(lastBuildOutput);
				if (lastBuildOk) {
					lastBuildOk = fr::Scripting.ReloadGameAssembly();
					if (!lastBuildOk) { lastBuildOutput += "\n[ScriptEngine] Build succeeded but reload failed - see console."; }
					else { UI.AddToConsole(" [Scripts] Rebuilt and reloaded GameScripts.dll"); }
				}
				else {
					UI.AddToConsole(" [Scripts] Build failed - see Scripts panel output");
				}
				buildInFlight = false;
			}

			ImGui::SameLine();
			ImGui::TextColored(lastBuildOk ? ImVec4(0.3f, 0.8f, 0.3f, 1.0f) : ImVec4(0.9f, 0.3f, 0.3f, 1.0f),
				lastBuildOk ? "OK" : "FAILED");

			ImGui::Separator();
			ImGui::Text("Script classes loaded:");
			for (const std::string& name : fr::Scripting.GetScriptClassNames()) {
				ImGui::BulletText("%s", name.c_str());
			}

			ImGui::Separator();
			ImGui::Text("Game/Scripts");
			ImGui::BeginChild("ScriptFiles", ImVec2(0, 120), true);
			{
				std::error_code ec;
				std::filesystem::path scriptsDir = fr::Scripting.GameSourceDir();
				if (std::filesystem::exists(scriptsDir, ec)) {
					for (const auto& entry : std::filesystem::directory_iterator(scriptsDir, ec)) {
						if (entry.path().extension() != ".cs") { continue; }
						std::string fileName = entry.path().filename().string();
						if (ImGui::Selectable(fileName.c_str())) {
							OpenInExternalEditor(entry.path());
						}
					}
				}
				else {
					ImGui::TextWrapped("%s", ("Not found: " + scriptsDir.string()).c_str());
				}
			}
			ImGui::EndChild();

			if (!lastBuildOutput.empty()) {
				ImGui::Separator();
				ImGui::Text("Last build output:");
				ImGui::BeginChild("ScriptBuildOutput", ImVec2(0, 0), true);
				ImGui::TextUnformatted(lastBuildOutput.c_str());
				ImGui::EndChild();
			}
		}
		ImGui::End();
	}
}

#endif // FRACTAL_CSHARP
