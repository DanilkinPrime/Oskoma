#pragma once

#include "CompUI.h"
#include "Core/Components/EntityName.h"

class NameTagUI : public CompUI {

public:
	NameTagUI(): buffer(), eName(nullptr) {}

	void Init(ECS::EntityID entity) override {
		isVisible = false;
		if (ECS::Manager.HasComponent<EntityName>(entity)) {
			eName = &ECS::Manager.GetComponent<EntityName>(entity);
			isVisible = true;
		}
	}

	void Show() override {	
		if (ImGui::CollapsingHeader("Name & Tag")) {
			ImGui::SetCurrentFont(ImGui::GetIO().Fonts->Fonts[1]);
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, FRAME_PADDING);
			ImGui::PushStyleColor(ImGuiCol_FrameBg, DARK);

			ImGui::BeginChildFrame(ImGui::GetID("basicframe"), ImVec2(0, 35));
			ImGui::PopStyleVar();
			ImGui::PopStyleColor();
			{
				ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(3, 3));
				// strcpy_s is MSVC-only; snprintf is the portable, safely-truncating
				// equivalent and this project is also built with G++ on Linux.
				snprintf(buffer, sizeof(buffer), "%s", eName->Value.c_str());
				if(ImGui::InputText("Entity Name", buffer, IM_ARRAYSIZE(buffer))) {
					eName->Value = std::string(buffer);
				}
				ImGui::PopStyleVar();
			}
			ImGui::EndChildFrame();
			ImGui::SetCurrentFont(ImGui::GetIO().Fonts->Fonts[0]);
		}
	}

private:
	char buffer[20];
	EntityName* eName;
};