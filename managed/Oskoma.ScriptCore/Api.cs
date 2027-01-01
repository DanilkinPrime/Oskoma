using System.Numerics;

namespace Oskoma;

/// <summary>Base class for game scripts. One instance per GameObject.</summary>
public abstract partial class Script
{
    public GameObject GameObject { get; internal set; } = null!;

    public virtual void OnCreate() { }
    public virtual void OnUpdate(float deltaTime) { }
    /// <summary>A physics body touched this one. speed is in meters per second.</summary>
    public virtual void OnCollision(GameObject other, float speed) { }
    /// <summary>The same moment as OnCollision, when the speed doesn't matter.</summary>
    public virtual void OnCollisionEnter(GameObject other) { }
    /// <summary>A dynamic body entered a trigger. Called on both objects.</summary>
    public virtual void OnTriggerEnter(GameObject other) { }
    /// <summary>This object is a UI button and was clicked.</summary>
    public virtual void OnClick() { }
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

    public Quaternion Rotation
    {
        get
        {
            float* q = stackalloc float[4];
            Native.Api.GetRotation(_id, q);
            return new Quaternion(q[0], q[1], q[2], q[3]);
        }
        set
        {
            float* q = stackalloc float[4] { value.X, value.Y, value.Z, value.W };
            Native.Api.SetRotation(_id, q);
        }
    }

    /// <summary>Size. Read-only: colliders are built when Play starts.</summary>
    public Vector3 Scale { get { Vector3 value; Native.Api.GetScale(_id, &value); return value; } }

    public Vector3 Forward => Vector3.Transform(-Vector3.UnitZ, Rotation);
    public Vector3 Right => Vector3.Transform(Vector3.UnitX, Rotation);
    public Vector3 Up => Vector3.Transform(Vector3.UnitY, Rotation);

    /// <summary>Turns around a world axis.</summary>
    public void Rotate(Vector3 axis, float degrees)
    {
        if (axis == Vector3.Zero) return;
        var turn = Quaternion.CreateFromAxisAngle(Vector3.Normalize(axis), degrees * MathF.PI / 180);
        Rotation = Quaternion.Normalize(turn * Rotation);
    }

    /// <summary>Sets angles in degrees: x = pitch, y = yaw, z = roll.</summary>
    public void SetEulerAngles(Vector3 degrees)
    {
        Vector3 r = degrees * (MathF.PI / 180);
        Rotation = Quaternion.CreateFromYawPitchRoll(r.Y, r.X, r.Z);
    }

    /// <summary>Points Forward at a world position.</summary>
    public void LookAt(Vector3 target)
    {
        Vector3 offset = target - Position;
        if (offset == Vector3.Zero) return;
        Vector3 d = Vector3.Normalize(offset);
        Rotation = Quaternion.CreateFromYawPitchRoll(
            MathF.Atan2(-d.X, -d.Z), MathF.Asin(Math.Clamp(d.Y, -1, 1)), 0);
    }

    // Physics: only dynamic bodies move.
    public Vector3 Velocity
    {
        get { Vector3 value; Native.Api.GetVelocity(_id, &value); return value; }
        set => Native.Api.SetVelocity(_id, &value);
    }

    /// <summary>Radians per second around each world axis.</summary>
    public Vector3 AngularVelocity
    {
        get { Vector3 value; Native.Api.GetAngularVelocity(_id, &value); return value; }
        set => Native.Api.SetAngularVelocity(_id, &value);
    }

    /// <summary>A sudden push, in kg m/s.</summary>
    public void AddImpulse(Vector3 impulse) => Native.Api.AddImpulse(_id, &impulse);

    /// <summary>A continuous push in newtons; call it in every OnUpdate while it acts.</summary>
    public void AddForce(Vector3 force) => AddImpulse(force * Time.DeltaTime);

    /// <summary>Emitted light. Above 0 the object blooms.</summary>
    public float Glow
    {
        get => Native.Api.GetGlow(_id);
        set => Native.Api.SetGlow(_id, value);
    }

    public void Destroy() => Native.Api.Destroy(_id);

    /// <summary>The script on this object, or null if it has none of this type.</summary>
    public T? GetScript<T>() where T : class => ScriptHost.Find<T>(_id);

    /// <summary>A copy of this object (model, physics, script, fields) at a position.</summary>
    public GameObject? Clone(Vector3 position)
    {
        ulong id = Native.Api.Clone(_id, &position);
        return id == 0 ? null : new GameObject(id);
    }

    public bool Visible
    {
        get => Native.Api.GetVisible(_id) != 0;
        set => Native.Api.SetVisible(_id, value ? 1 : 0);
    }

    /// <summary>The label of a UI text or button.</summary>
    public string Text
    {
        get
        {
            var buffer = new byte[Native.Api.GetText(_id, null, 0) + 1];
            fixed (byte* p = buffer) Native.Api.GetText(_id, p, buffer.Length);
            return System.Text.Encoding.UTF8.GetString(buffer, 0, buffer.Length - 1);
        }
        set
        {
            fixed (byte* p = Native.Utf8(value)) Native.Api.SetText(_id, p);
        }
    }
    internal ulong Id => _id;

    /// <summary>The first script of a type in the scene, such as a game manager.</summary>
    public static T? FindScript<T>() where T : class => ScriptHost.FindAny<T>();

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

public static class Time
{
    public static float DeltaTime { get; internal set; }
}

public readonly record struct RaycastHit(GameObject GameObject, Vector3 Point, Vector3 Normal, float Distance);

public static unsafe class Physics
{
    /// <summary>Finds the closest collider along a ray. Only works during Play.</summary>
    public static bool Raycast(Vector3 origin, Vector3 direction, float maxDistance,
                               out RaycastHit hit, GameObject? ignore = null)
    {
        NativeRayHit native;
        if (Native.Api.Raycast(&origin, &direction, maxDistance, ignore?.Id ?? 0, &native) == 0)
        {
            hit = default;
            return false;
        }
        hit = new RaycastHit(new GameObject(native.Id), native.Point, native.Normal, native.Distance);
        return true;
    }
}

/// <summary>The game camera.</summary>
public static unsafe class Camera
{
    public static Vector3 Position
    {
        get { Vector3 p, f; Native.Api.GetCamera(&p, &f); return p; }
        set => Native.Api.SetCameraPosition(&value);
    }
    public static Vector3 Forward { get { Vector3 p, f; Native.Api.GetCamera(&p, &f); return f; } }
    public static void LookAt(Vector3 target) => Native.Api.CameraLookAt(&target);
}

public static unsafe class Engine
{
    /// <summary>Closes the game (in the editor: stops Play).</summary>
    public static void Quit() => Native.Api.Quit();

    /// <summary>Switches to assets/scenes/name.json after this frame.</summary>
    public static void LoadScene(string name)
    {
        fixed (byte* text = Native.Utf8(name)) Native.Api.LoadScene(text);
    }
}

public static unsafe class Log
{
    public static void Info(string message)
    {
        fixed (byte* text = Native.Utf8(message)) Native.Api.Log(text);
    }
}
