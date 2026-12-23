#pragma once

#if defined(FRACTAL_CSHARP)

// This header has no declarations of its own: every function it provides is a
// plain `extern "C"` export (see ScriptGlue.cpp) that the managed side resolves
// by *name* through NativeLibrary.GetMainProgramHandle() (see
// Fractal.ScriptCore.ScriptEngine.ResolveNativeLibrary in Game/ScriptCore).
// It exists only so Engine.cpp has something to #include to guarantee this
// translation unit gets linked in (GLOB_RECURSE already picks up the .cpp, but
// an unreferenced static-library member can otherwise be dropped by the
// linker) and as the canonical list of the native <-> managed contract.
//
// Keep this in sync, function-for-function, with
// Game/ScriptCore/InternalCalls.cs.
namespace fr::ScriptGlue {
	// No-op; referencing it from Engine.cpp is enough to pull ScriptGlue.cpp's
	// object file (and therefore its exported symbols) into the final binary.
	void EnsureLinked();
}

#endif // FRACTAL_CSHARP
