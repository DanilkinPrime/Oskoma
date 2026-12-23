#pragma once

#if defined(FRACTAL_CSHARP)

#include "pch.h"
#include "../UiLayer.h"
#include "Core/Engine.h"
#include "Core/Scripting/CSharp/ScriptEngine.h"
#include "Core/Components/CsScript.h"

#include "VendorE/IMGUI/imgui_internal.h"

// Inspector UI for the CsScript component: a dropdown of every script class
// currently loaded from GameScripts.dll, plus a manual text field as a
// fallback for when nothing has been built yet or the class isn't found
// (e.g. typing it ahead of writing the class).
class ScriptUI : public CompUI {
public:
	void Init(ECS::EntityID entity) override {
		isVisible = false;
		if (ECS::Manager.HasComponent<CsScript>(entity)) {
			script = &ECS::Manager.GetComponent<CsScript>(entity);
			isVisible = true;
		}
	}

	void Show() override {
		if (!ImGui::CollapsingHeader("C# Script")) { return; }

		ImGui::PushStyleColor(ImGuiCol_FrameBg, DARK);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(3, 3));
		ImGui::BeginChildFrame(ImGui::GetID("CsScript"), ImVec2(0, 60));

		if (!fr::Scripting.IsAvailable()) {
			ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.2f, 1.0f), "C# scripting unavailable");
			ImGui::TextWrapped("See the console for why - usually a missing .NET 8 runtime or an unbuilt Game/ScriptCore.");
		}
		else {
			std::vector<std::string> classNames = fr::Scripting.GetScriptClassNames();

			ImGui::Text("Class");
			ImGui::SameLine();
			ImGui::SetNextItemWidth(-1);
			if (ImGui::BeginCombo("##ScriptClass", script->ClassName.empty() ? "(none)" : script->ClassName.c_str())) {
				if (ImGui::Selectable("(none)", script->ClassName.empty())) {
					script->ClassName.clear();
				}
				for (const std::string& name : classNames) {
					bool selected = (name == script->ClassName);
					if (ImGui::Selectable(name.c_str(), selected)) {
						script->ClassName = name;
					}
				}
				ImGui::EndCombo();
			}

			if (!script->ClassName.empty() && !fr::Scripting.HasScriptClass(script->ClassName)) {
				ImGui::TextColored(ImVec4(0.9f, 0.3f, 0.3f, 1.0f), "Class not found in the last build.");
			}
		}

		ImGui::PopStyleColor();
		ImGui::PopStyleVar();
		ImGui::EndChildFrame();
	}

private:
	CsScript* script = nullptr;
};

#endif // FRACTAL_CSHARP
