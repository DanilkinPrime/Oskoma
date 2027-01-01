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
    private static readonly List<Script> Pending = new();   // OnCreate not yet called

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
    public static void Clear()
    {
        Scripts.Clear();
        Pending.Clear();
    }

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
        Pending.Clear();
        _game = null;
        _context?.Unload();
        _context = null;
        GC.Collect();
        GC.WaitForPendingFinalizers();
    }

    // Only builds the instance. OnCreate runs at the start of the next Update, when
    // every script exists, so OnCreate can already use GetScript<T>().
    [UnmanagedCallersOnly]
    public static void Create(ulong id, byte* className, byte* fields)
    {
        string name = Marshal.PtrToStringUTF8((nint)className)!;
        try
        {
            Script? script = Instantiate(name);
            if (script == null) return;
            script.GameObject = new GameObject(id);
            Exports.Apply(script, Marshal.PtrToStringUTF8((nint)fields)!);
            Scripts.Add((script.GameObject, script));
            Pending.Add(script);
        }
        catch (Exception e)
        {
            Log.Info($"Cannot create {name}: {e}");
        }
    }

    private static Script? Instantiate(string name)
    {
        Type? type = _game?.GetType(name);
        if (type != null && type.IsSubclassOf(typeof(Script)))
            return (Script)Activator.CreateInstance(type)!;
        Log.Info($"No script class '{name}' in Game.dll");
        return null;
    }

    internal static T? Find<T>(ulong id) where T : class
    {
        foreach (var (target, script) in Scripts)
            if (target.Id == id && script is T match && target.Exists) return match;
        return null;
    }

    internal static T? FindAny<T>() where T : class
    {
        foreach (var (target, script) in Scripts)
            if (script is T match && target.Exists) return match;
        return null;
    }

    // Runs a callback of one script. A script that throws is logged and disabled.
    private static void Guard(Script script, string callback, Action action)
    {
        try { action(); }
        catch (Exception e)
        {
            Log.Info($"{script.GetType().Name}.{callback} failed, script disabled: {e}");
            Scripts.RemoveAll(entry => entry.Script == script);
        }
    }

    // A copy, because a callback that fails changes the list.
    private static (GameObject Target, Script Script)[] Snapshot() => Scripts.ToArray();

    [UnmanagedCallersOnly]
    public static void Update(float deltaTime)
    {
        Time.DeltaTime = deltaTime;
        Script[] created = Pending.ToArray();
        Pending.Clear();
        foreach (Script script in created) Guard(script, "OnCreate", script.OnCreate);

        foreach (var (target, script) in Snapshot())
        {
            if (!Scripts.Contains((target, script))) continue;
            if (!target.Exists) { Scripts.Remove((target, script)); continue; }
            Guard(script, "OnUpdate", () =>
            {
                script.OnUpdate(deltaTime);
                script.Tick(deltaTime);
            });
        }
    }

    [UnmanagedCallersOnly]
    public static void Click(ulong id)
    {
        foreach (var (target, script) in Snapshot())
            if (target.Id == id) Guard(script, "OnClick", script.OnClick);
    }

    [UnmanagedCallersOnly]
    public static void Collision(ulong a, ulong b, float speed)
    {
        foreach (var (target, script) in Snapshot())
        {
            if (target.Id != a && target.Id != b) continue;
            var other = new GameObject(target.Id == a ? b : a);
            Guard(script, "OnCollision", () =>
            {
                script.OnCollisionEnter(other);
                script.OnCollision(other, speed);
            });
        }
    }

    [UnmanagedCallersOnly]
    public static void Trigger(ulong a, ulong b)
    {
        foreach (var (target, script) in Snapshot())
        {
            if (target.Id != a && target.Id != b) continue;
            var other = new GameObject(target.Id == a ? b : a);
            Guard(script, "OnTriggerEnter", () => script.OnTriggerEnter(other));
        }
    }

    [UnmanagedCallersOnly]
    public static void SetFields(ulong id, byte* fields)
    {
        string values = Marshal.PtrToStringUTF8((nint)fields)!;
        foreach (var (target, script) in Snapshot())
            if (target.Id == id) Guard(script, "SetFields", () => Exports.Apply(script, values));
    }

    // JSON description of the [Export] fields of a class, zero terminated.
    [UnmanagedCallersOnly]
    public static int ListFields(byte* className, byte* buffer, int capacity)
    {
        string name = Marshal.PtrToStringUTF8((nint)className)!;
        buffer[0] = 0;
        try
        {
            Script? script = Instantiate(name);
            if (script == null) return 0;
            byte[] bytes = Exports.Describe(script);
            if (bytes.Length >= capacity) return 0;
            bytes.CopyTo(new Span<byte>(buffer, capacity));
            buffer[bytes.Length] = 0;
            return bytes.Length;
        }
        catch (Exception e)
        {
            Log.Info($"Cannot read the fields of {name}: {e.Message}");
            return 0;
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
