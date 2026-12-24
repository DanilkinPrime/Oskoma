#include <pch.h>
#include <Core/Log.h>
#include <Core/Timer/Timer.h>
#include <Core/Engine.h>
#include <Core/Resource/Resource.h>
#include <Events/EventSystem.h>
#include "Editor/UiLayer.h"
#include "Systems/EditorCameraSystem.h"

using namespace fr;

int main(int argc, char** argv) {
	Core.Initialize();
    UI.Initialiaze();

	ECS::Manager.AddEditorSystem<EditorCameraSystem>();
	ECS::Manager.ActivateEditorSystems();
	Timer.Initialize();
	
	while (Core.Run()) {
		Timer.Tick();
		Events.Poll();
		Core.Update();

		if (!Core.GameRun()) {
			Core.SetViewport(UI.ViewSize());
			UI.Display();
		}
		Core.Render();

		static int frame = 0;
		if (frame < 3) { INFO("Frame drawn"); frame++; }
	}

	return FR_NULL;
}
