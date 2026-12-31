using System.Reflection;
using System.Runtime.InteropServices;
using System.Runtime.Loader;

namespace Oskoma;

// Entry points called by the C++ engine. An exception must never cross into C++.
public static unsafe class ScriptHost
{
    // Collectible, so the old game code can be thrown away on reload.
    private sealed class GameContext : AssemblyLoadContext
    {
        public GameContext() : base("Game", isCollectible: true) { }

        // hostfxr loads this assembly in its own context. Game.dll must share that
        // copy, otherwise its Script class would be a different type from ours.
        protected override Assembly? Load(AssemblyName name) =>
            name.Name == typeof(ScriptHost).Assembly.GetName().Name ? typeof(ScriptHost).Assembly : null;
    }

    private static GameContext? _context;
    private static Assembly? _game;
    private static readonly List<(GameObject Target, Script Script)> Scripts = new();

    [UnmanagedCallersOnly]
    public static void Init(nint api) => Native.Api = *(NativeApi*)api;

    [UnmanagedCallersOnly]
    public static int Load(byte* path)
    {
        try
        {
            string dll = Marshal.PtrToStringUTF8((nint)path)!;
            var context = new GameContext();
            // Loading from memory leaves the files unlocked for the next build.
            using var code = new MemoryStream(File.ReadAllBytes(dll));
            string pdb = Path.ChangeExtension(dll, ".pdb");
            using var symbols = File.Exists(pdb) ? new MemoryStream(File.ReadAllBytes(pdb)) : null;
            Assembly game = context.LoadFromStream(code, symbols);

            Release();
            _context = context;
            _game = game;
            return 1;
        }
        catch (Exception e)
        {
            Log.Info($"Cannot load game code: {e.Message}");
            return 0;
        }
    }

    [UnmanagedCallersOnly]
    public static void Unload() => Release();

    [UnmanagedCallersOnly]
    public static void Clear() => Scripts.Clear();

    // Newline-separated class names, zero terminated, for the editor's script list.
    [UnmanagedCallersOnly]
    public static int ListScripts(byte* buffer, int capacity)
    {
        try
        {
            var names = _game?.GetTypes()
                .Where(t => !t.IsAbstract && t.IsSubclassOf(typeof(Script)))
                .Select(t => t.FullName)
                .Order() ?? Enumerable.Empty<string?>();
            byte[] bytes = System.Text.Encoding.UTF8.GetBytes(string.Join('\n', names));
            int length = Math.Min(bytes.Length, capacity - 1);
            bytes.AsSpan(0, length).CopyTo(new Span<byte>(buffer, capacity));
            buffer[length] = 0;
            return length;
        }
        catch (Exception e)
        {
            Log.Info($"Cannot list scripts: {e.Message}");
            return 0;
        }
    }

    private static void Release()
    {
        Scripts.Clear();
        _game = null;
        _context?.Unload();
        _context = null;
        GC.Collect();
        GC.WaitForPendingFinalizers();
    }

    [UnmanagedCallersOnly]
    public static void Create(ulong id, byte* className)
    {
        string name = Marshal.PtrToStringUTF8((nint)className)!;
        try
        {
            Type? type = _game?.GetType(name);
            if (type == null || !type.IsSubclassOf(typeof(Script)))
            {
                Log.Info($"No script class '{name}' in Game.dll");
                return;
            }
            var script = (Script)Activator.CreateInstance(type)!;
            script.GameObject = new GameObject(id);
            script.OnCreate();
            Scripts.Add((script.GameObject, script));
        }
        catch (Exception e)
        {
            Log.Info($"{name}.OnCreate failed: {e}");
        }
    }

    [UnmanagedCallersOnly]
    public static void Update(float deltaTime)
    {
        Time.DeltaTime = deltaTime;
        for (int i = Scripts.Count - 1; i >= 0; --i)
        {
            var (target, script) = Scripts[i];
            if (!target.Exists) { Scripts.RemoveAt(i); continue; }
            try { script.OnUpdate(deltaTime); }
            catch (Exception e)
            {
                Log.Info($"{script.GetType().Name} disabled: {e}");
                Scripts.RemoveAt(i);
            }
        }
    }

    [UnmanagedCallersOnly]
    public static void Click(ulong id)
    {
        for (int i = Scripts.Count - 1; i >= 0; --i)
        {
            var (target, script) = Scripts[i];
            if (target.Id != id) continue;
            try { script.OnClick(); }
            catch (Exception e)
            {
                Log.Info($"{script.GetType().Name} disabled: {e}");
                Scripts.RemoveAt(i);
            }
        }
    }

    [UnmanagedCallersOnly]
    public static void Collision(ulong a, ulong b, float speed)
    {
        for (int i = Scripts.Count - 1; i >= 0; --i)
        {
            var (target, script) = Scripts[i];
            if (target.Id != a && target.Id != b) continue;
            try { script.OnCollision(new GameObject(target.Id == a ? b : a), speed); }
            catch (Exception e)
            {
                Log.Info($"{script.GetType().Name} disabled: {e}");
                Scripts.RemoveAt(i);
            }
        }
    }

    [UnmanagedCallersOnly]
    public static int Call(byte* typeName, byte* methodName)
    {
        string type = Marshal.PtrToStringUTF8((nint)typeName)!;
        string method = Marshal.PtrToStringUTF8((nint)methodName)!;
        try
        {
            MethodInfo? info = _game?.GetType(type)?.GetMethod(method, BindingFlags.Public | BindingFlags.Static, Type.EmptyTypes);
            if (info == null) { Log.Info($"Method {type}.{method}() not found"); return 0; }
            info.Invoke(null, null);
            return 1;
        }
        catch (Exception e)
        {
            Log.Info($"{type}.{method}() failed: {e.InnerException ?? e}");
            return 0;
        }
    }
}
