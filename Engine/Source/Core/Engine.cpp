#include "pch.h"
#include "Engine.h"
#include "Scene/Entity.h"

#include "Events/GLFWImp.h"

#include "Core/Systems.h"
#include "Core/Components.h"
#include "Scene/SceneSerializer.h"
#include "Window.h"
#include "Core/Log.h"

#if defined(FRACTAL_CSHARP)
#include "Core/Scripting/CSharp/ScriptEngine.h"
#include "Core/Scripting/CSharp/ScriptGlue.h"
#endif

namespace {
	// Where Play-mode's "discard whatever scripts/physics did while playing"
	// restore reads from - written by StartGame(), consumed & deleted by
	// StopGame(). Not a user-facing scene file.
	constexpr const char* PLAY_MODE_SNAPSHOT_PATH = ".fractal_playmode_snapshot.xml";
}

namespace fr {

	Engine::~Engine() {
#if defined(FRACTAL_CSHARP)
		Scripting.Shutdown();
#endif
		glfwTerminate();
	}

		Engine::Engine() : isRunning(true), isGameRunnig(false), viewSize(0), window(nullptr), shadowBuffer(nullptr), outputBuffer(nullptr) {
	}


	FRuint Engine::Initialize() {
		INFO("Loading Fractal Engine!");
        #if defined(FR_BULID)
			std::string WinName = WINDOW_NAME;
		#else
			std::string WinName = "Fractal Engine " VERSION;
		#endif

		FRWindow* FRWin = new FRWindow(WinName.c_str());
        Resource.Initialize();
		shadowBuffer = FRWin->GetDepthBuffer();
		outputBuffer = FRWin->outputBuffer;
		window = FRWin->GetWindow();
		// register component list
		ECS::Manager.RegisterCompList<Camera>();
		ECS::Manager.RegisterCompList<Transform>();
		ECS::Manager.RegisterCompList<RigidBody>();
		ECS::Manager.RegisterCompList<SpotLight>();
		ECS::Manager.RegisterCompList<EntityName>();
		ECS::Manager.RegisterCompList<PointLight>();
		ECS::Manager.RegisterCompList<MeshRenderer>();
		ECS::Manager.RegisterCompList<ModelRenderer>();
		ECS::Manager.RegisterCompList<SpriteRenderer>();
		ECS::Manager.RegisterCompList<DirectionalLight>();

		// register component factory
		ECS::Registrar<RigidBody>("RigidBody");
		ECS::Registrar<SpotLight>("Spot Light");
		ECS::Registrar<PointLight>("Point Light");
		ECS::Registrar<MeshRenderer>("MeshRenderer");
		ECS::Registrar<ModelRenderer>("ModelRenderer");
		ECS::Registrar<SpriteRenderer>("SpriteRenderer");
		ECS::Registrar<DirectionalLight>("Directional Light");
		ECS::Registrar<Camera>("Camera");

		// register systems
		ECS::Manager.AddSystem<SpotLightSystem>();
		ECS::Manager.AddSystem<PointLightSystem>();
		ECS::Manager.AddSystem<DirectionalLightSystem>();
		ECS::Manager.AddSystem<SkyBoxRendererSystem>();

		ECS::Manager.AddSystem<MeshRendererSystem>();
		ECS::Manager.AddSystem<ModelRendererSystem>();
		ECS::Manager.AddSystem<SpriteRendererSystem>();

		// editor system will be removed at runtime
		ECS::Manager.AddEditorSystem<GridRendererSystem>();

		// runtime systems will be added at runtime
		ECS::Manager.AddRuntimeSystem<CameraSystem>();
		ECS::Manager.AddRuntimeSystem<PhysicsSystem>();

#if defined(FRACTAL_CSHARP)
		ECS::Manager.RegisterCompList<CsScript>();
		ECS::Registrar<CsScript>("C# Script");
		ECS::Manager.AddRuntimeSystem<ScriptSystem>();

		ScriptGlue::EnsureLinked();
		Scripting.Init();
#endif

		ECS::Manager.ActivateEditorSystems();
		ECS::Manager.Start();

		glfwSetKeyCallback(window, GlfwImpl::KeyboardCallback);
		glfwSetScrollCallback(window, GlfwImpl::MouseScrollCallback);
		glfwSetCursorPosCallback(window, GlfwImpl::MouseMotionCallback);
		glfwSetWindowCloseCallback(window, GlfwImpl::WindowCloseCallback);
		glfwSetMouseButtonCallback(window, GlfwImpl::MouseButtonCallback);
		glfwSetFramebufferSizeCallback(window, GlfwImpl::WindowResizedCallback);

		Dispatcher.AddListener<WindowCloseEvent>(std::bind(&Engine::OnQuit, this, _1));
		Dispatcher.AddListener<ViewportResizedEvent>(std::bind(&Engine::OnViewportResized, this, _1));

		return FR_NULL;
	}

	void Engine::Update() {
		// While Play mode is paused, every runtime system (scripts, physics,
		// camera) simply stops ticking; rendering still happens below so the
		// last frame stays visible instead of freezing on a stale image.
		if (!(isGameRunnig && isGamePaused)) {
			ECS::Manager.Update();
		}

		if (!isGameRunnig) {
			outputBuffer->Clear();
			ECS::Manager.Render();

			// Scene is in the offscreen buffer; switch to the window so the UI is drawn there.
			GLCALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
			GLCALL(glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT));
		}
		else {
			if (Events.IsKeyPressed(FR_KEY_ESCAPE)) {
				#ifndef FR_BULID
					StopGame();
				#endif
			}
			glfwGetWindowSize(window, &viewSize.x, &viewSize.y);
			GLCALL(glViewport(0, 0, viewSize.x, viewSize.y));
		}
	}

	void Engine::Render() {
		GLCALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
		// Do not clear while editing: that would erase the UI drawn just before this.
		if (isGameRunnig) {
			GLCALL(glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT));
			ECS::Manager.Render();
		}

		#if defined(FR_BULID)
				Core.StartGame();
		#endif

		glfwSwapBuffers(window);
	}

	void Engine::StartGame() {
		if (isGameRunnig) { return; }
		INFO("Starting Game!");

#ifndef FR_BULID
		// Snapshot the scene exactly as the editor left it, so StopGame() can
		// discard anything scripts/physics did while playing (moved entities,
		// spawned/destroyed entities, ...) instead of leaving the edited scene
		// mutated.
		Serializer.SaveScene(PLAY_MODE_SNAPSHOT_PATH);
#endif

		ECS::Manager.DeactivateEditorSystems();
		ECS::Manager.ActivateRuntimeSystems();
		isGameRunnig = true;
		isGamePaused = false;
	}

	void Engine::StopGame() {
		if (!isGameRunnig) { return; }
		INFO("Stopping Game");
		isGameRunnig = false;
		isGamePaused = false;
		ECS::Manager.DeactivateRuntimeSystems();
		ECS::Manager.ActivateEditorSystems();

#ifndef FR_BULID
		// LoadScene() only ever *adds* entities, so everything the game created or
		// mutated has to be thrown away first, otherwise the restored scene would
		// be duplicated on top of the played one.
		const std::vector<ECS::EntityID> played(ECS::Manager.ActiveEntities().begin(), ECS::Manager.ActiveEntities().end());
		for (const ECS::EntityID entity : played) {
			ECS::Manager.DestroyEntity(entity);
		}
		Serializer.LoadScene(PLAY_MODE_SNAPSHOT_PATH);
		std::remove(PLAY_MODE_SNAPSHOT_PATH);
#endif
	}

	void Engine::PauseGame() {
		if (isGameRunnig) { isGamePaused = true; INFO("Game Paused"); }
	}

	void Engine::ResumeGame() {
		if (isGameRunnig) { isGamePaused = false; INFO("Game Resumed"); }
	}
}
