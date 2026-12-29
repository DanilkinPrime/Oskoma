using System.Numerics;

namespace Oskoma;

/// <summary>Base class for game scripts. One instance per GameObject.</summary>
public abstract class Script
{
    public GameObject GameObject { get; internal set; } = null!;

    public virtual void OnCreate() { }
    public virtual void OnUpdate(float deltaTime) { }
}

/// <summary>A handle to an object that lives in C++.</summary>
public sealed unsafe class GameObject
{
    private readonly ulong _id;
    internal GameObject(ulong id) => _id = id;

    public bool Exists => Native.Api.Exists(_id) != 0;

    public Vector3 Position
    {
        get { Vector3 value; Native.Api.GetPosition(_id, &value); return value; }
        set => Native.Api.SetPosition(_id, &value);
    }

    public void Rotate(Vector3 axis, float degrees) => Native.Api.Rotate(_id, &axis, degrees);
    public void Destroy() => Native.Api.Destroy(_id);

    public static GameObject? Find(string name)
    {
        fixed (byte* text = Native.Utf8(name))
        {
            ulong id = Native.Api.FindByName(text);
            return id == 0 ? null : new GameObject(id);
        }
    }
}

// Values are GLFW key codes.
public enum Key
{
    Space = 32,
    A = 65, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Escape = 256, Enter, Tab, Backspace,
    Right = 262, Left, Down, Up,
    LeftShift = 340, LeftControl,
}

public static unsafe class Input
{
    public static bool IsKeyDown(Key key) => Native.Api.IsKeyDown((int)key) != 0;
    public static bool WasKeyPressed(Key key) => Native.Api.WasKeyPressed((int)key) != 0;
}

public static unsafe class Log
{
    public static void Info(string message)
    {
        fixed (byte* text = Native.Utf8(message)) Native.Api.Log(text);
    }
}
