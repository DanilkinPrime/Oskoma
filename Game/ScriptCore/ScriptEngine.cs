using System.Reflection;
using System.Runtime.InteropServices;

namespace Fractal.ScriptCore
{
    /// <summary>
    /// Entry points called directly by the native ScriptEngine (see
    /// Engine/Source/Core/Scripting/CSharp/ScriptEngine.cpp) via
    /// hostfxr's load_assembly_and_get_function_pointer, using the
    /// UNMANAGEDCALLERSONLY_METHOD sentinel - no separate contract assembly
    /// is required, the [UnmanagedCallersOnly] signature here must simply match
    /// the native function-pointer typedef exactly.
    /// </summary>
    public static unsafe class ScriptEngine
    {
        private static GameAssemblyLoadContext? _loadContext;
        private static Assembly? _gameAssembly;

        private static readonly Dictionary<string, Type> _entityClasses = new();
        private static readonly Dictionary<int, ScriptableEntity> _instances = new();

        [UnmanagedCallersOnly]
        public static void Initialize()
        {
            NativeLibrary.SetDllImportResolver(typeof(InternalCalls).Assembly, ResolveNativeLibrary);
            Console.WriteLine("[FractalScriptCore] Initialized.");
        }

        private static IntPtr ResolveNativeLibrary(string libraryName, Assembly assembly, DllImportSearchPath? searchPath)
        {
            // All native calls are implemented inside the host executable itself
            // (Editor/Runtime), which is built with ENABLE_EXPORTS so these symbols
            // are visible to the managed side without any extra native DLL/SO.
            if (libraryName == "FractalNative")
            {
                return NativeLibrary.GetMainProgramHandle();
            }
            return IntPtr.Zero;
        }

        [UnmanagedCallersOnly]
        public static byte LoadGameAssembly(IntPtr assemblyPathUtf8)
        {
            string? path = Marshal.PtrToStringUTF8(assemblyPathUtf8);
            if (string.IsNullOrEmpty(path) || !File.Exists(path))
            {
                Console.Error.WriteLine($"[FractalScriptCore] Game assembly not found: '{path}'");
                return 0;
            }

            try
            {
                UnloadGameAssemblyInternal();

                _loadContext = new GameAssemblyLoadContext();

                // Load from a byte buffer (not LoadFromAssemblyPath) so the DLL file
                // on disk is not locked - this is what makes rebuild-while-running
                // ("hot reload") possible on Windows as well as Linux.
                byte[] bytes = File.ReadAllBytes(path);
                using var stream = new MemoryStream(bytes);
                _gameAssembly = _loadContext.LoadFromStream(stream);

                _entityClasses.Clear();
                foreach (Type type in _gameAssembly.GetTypes())
                {
                    if (type.IsSubclassOf(typeof(ScriptableEntity)) && !type.IsAbstract)
                    {
                        _entityClasses[type.FullName ?? type.Name] = type;
                    }
                }

                Console.WriteLine($"[FractalScriptCore] Loaded '{Path.GetFileName(path)}' ({_entityClasses.Count} script class(es)).");
                return 1;
            }
            catch (Exception ex)
            {
                Console.Error.WriteLine($"[FractalScriptCore] Failed to load game assembly: {ex}");
                return 0;
            }
        }

        [UnmanagedCallersOnly]
        public static void UnloadGameAssembly() => UnloadGameAssemblyInternal();

        private static void UnloadGameAssemblyInternal()
        {
            foreach (var instance in _instances.Values)
            {
                SafeInvoke(() => instance.InvokeOnDestroy());
            }
            _instances.Clear();
            _entityClasses.Clear();
            _gameAssembly = null;

            if (_loadContext is null)
            {
                return;
            }

            var contextRef = new WeakReference(_loadContext, trackResurrection: true);
            _loadContext.Unload();
            _loadContext = null;

            // The CLR unloads a collectible ALC asynchronously once nothing
            // references it; a few GC passes is the documented way to force that
            // to happen deterministically before we hand control back to the host.
            for (int i = 0; contextRef.IsAlive && i < 10; i++)
            {
                GC.Collect();
                GC.WaitForPendingFinalizers();
            }
        }

        [UnmanagedCallersOnly]
        public static byte HasScriptClass(IntPtr classNameUtf8)
        {
            string? className = Marshal.PtrToStringUTF8(classNameUtf8);
            return (byte)(className is not null && _entityClasses.ContainsKey(className) ? 1 : 0);
        }

        /// <summary>Newline-separated list of available script class names, for the editor's picker. Free with FreeString.</summary>
        [UnmanagedCallersOnly]
        public static IntPtr GetScriptClassNames()
        {
            string joined = string.Join('\n', _entityClasses.Keys);
            return Marshal.StringToCoTaskMemUTF8(joined);
        }

        [UnmanagedCallersOnly]
        public static void FreeString(IntPtr ptr)
        {
            if (ptr != IntPtr.Zero)
            {
                Marshal.FreeCoTaskMem(ptr);
            }
        }

        [UnmanagedCallersOnly]
        public static byte CreateInstance(int entityId, IntPtr classNameUtf8)
        {
            string? className = Marshal.PtrToStringUTF8(classNameUtf8);
            if (className is null || !_entityClasses.TryGetValue(className, out Type? type))
            {
                Console.Error.WriteLine($"[FractalScriptCore] Unknown script class '{className}'.");
                return 0;
            }

            if (Activator.CreateInstance(type) is not ScriptableEntity instance)
            {
                return 0;
            }

            instance.EntityId = entityId;
            _instances[entityId] = instance;
            return 1;
        }

        [UnmanagedCallersOnly]
        public static void OnCreateEntity(int entityId)
        {
            if (_instances.TryGetValue(entityId, out var instance))
            {
                SafeInvoke(() => instance.InvokeOnCreate());
            }
        }

        [UnmanagedCallersOnly]
        public static void OnUpdateEntity(int entityId, float deltaTime)
        {
            if (_instances.TryGetValue(entityId, out var instance))
            {
                SafeInvoke(() => instance.InvokeOnUpdate(deltaTime));
            }
        }

        [UnmanagedCallersOnly]
        public static void OnDestroyEntity(int entityId)
        {
            if (_instances.TryGetValue(entityId, out var instance))
            {
                SafeInvoke(() => instance.InvokeOnDestroy());
                _instances.Remove(entityId);
            }
        }

        // A script throwing must never unwind into native code (undefined behaviour
        // across the P/Invoke boundary) - log it and keep the rest of the scene running.
        private static void SafeInvoke(Action action)
        {
            try
            {
                action();
            }
            catch (Exception ex)
            {
                Console.Error.WriteLine($"[FractalScriptCore] Script exception: {ex}");
            }
        }
    }
}
