using System.Runtime.InteropServices;

namespace Fractal.ScriptCore
{
    // Every extern here must have a matching extern "C" export in
    // Engine/Source/Core/Scripting/CSharp/ScriptGlue.cpp. The native host process
    // exports these symbols itself (see ENABLE_EXPORTS in CMake), and
    // ScriptEngine.Initialize() below points the "FractalNative" pseudo-library at
    // the main program module, so no separate native DLL/SO is ever loaded for this.
    internal static class InternalCalls
    {
        private const string LIB = "FractalNative";

        // --- Logging ---
        [DllImport(LIB)] internal static extern void Log_Info([MarshalAs(UnmanagedType.LPUTF8Str)] string message);
        [DllImport(LIB)] internal static extern void Log_Warn([MarshalAs(UnmanagedType.LPUTF8Str)] string message);
        [DllImport(LIB)] internal static extern void Log_Error([MarshalAs(UnmanagedType.LPUTF8Str)] string message);

        // --- Entity / Transform ---
        [DllImport(LIB)] internal static extern void Transform_GetPosition(int entityId, out Vector3 outPosition);
        [DllImport(LIB)] internal static extern void Transform_SetPosition(int entityId, ref Vector3 position);
        [DllImport(LIB)] internal static extern void Transform_GetRotation(int entityId, out Vector3 outRotation);
        [DllImport(LIB)] internal static extern void Transform_SetRotation(int entityId, ref Vector3 rotation);
        [DllImport(LIB)] internal static extern void Transform_GetScale(int entityId, out Vector3 outScale);
        [DllImport(LIB)] internal static extern void Transform_SetScale(int entityId, ref Vector3 scale);

        [DllImport(LIB)] internal static extern byte Entity_HasComponent(int entityId, [MarshalAs(UnmanagedType.LPUTF8Str)] string componentTypeName);
        [DllImport(LIB)] internal static extern int Entity_FindEntityByName([MarshalAs(UnmanagedType.LPUTF8Str)] string name);
        [DllImport(LIB)] internal static extern void Entity_Destroy(int entityId);

        // --- Input ---
        [DllImport(LIB)] internal static extern byte Input_IsKeyDown(int keyCode);
        [DllImport(LIB)] internal static extern byte Input_IsMouseButtonDown(int button);
    }
}
