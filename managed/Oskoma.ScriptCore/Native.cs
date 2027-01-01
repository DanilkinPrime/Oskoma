using System.Numerics;
using System.Text;

namespace Oskoma;

// Function pointers into the engine. Same order as NativeApi in ScriptEngine.cpp.
#pragma warning disable CS0649   // the fields are filled in by C++
internal unsafe struct NativeApi
{
    public delegate* unmanaged<byte*, void> Log;
    public delegate* unmanaged<int, int> IsKeyDown;
    public delegate* unmanaged<int, int> WasKeyPressed;
    public delegate* unmanaged<ulong, int> Exists;
    public delegate* unmanaged<byte*, ulong> FindByName;
    public delegate* unmanaged<ulong, Vector3*, void> GetPosition;
    public delegate* unmanaged<ulong, Vector3*, void> SetPosition;
    public delegate* unmanaged<ulong, float*, void> GetRotation;
    public delegate* unmanaged<ulong, float*, void> SetRotation;
    public delegate* unmanaged<ulong, Vector3*, void> GetScale;
    public delegate* unmanaged<ulong, void> Destroy;
    public delegate* unmanaged<ulong, Vector3*, void> GetVelocity;
    public delegate* unmanaged<ulong, Vector3*, void> SetVelocity;
    public delegate* unmanaged<ulong, Vector3*, void> GetAngularVelocity;
    public delegate* unmanaged<ulong, Vector3*, void> SetAngularVelocity;
    public delegate* unmanaged<ulong, Vector3*, void> AddImpulse;
    public delegate* unmanaged<ulong, float> GetGlow;
    public delegate* unmanaged<ulong, float, void> SetGlow;
    public delegate* unmanaged<Vector3*, Vector3*, void> GetCamera;
    public delegate* unmanaged<Vector3*, Vector3*, float, ulong, NativeRayHit*, int> Raycast;
    public delegate* unmanaged<Vector3*, void> SetCameraPosition;
    public delegate* unmanaged<Vector3*, void> CameraLookAt;
    public delegate* unmanaged<ulong, byte*, int, int> GetText;
    public delegate* unmanaged<ulong, byte*, void> SetText;
    public delegate* unmanaged<ulong, int> GetVisible;
    public delegate* unmanaged<ulong, int, void> SetVisible;
    public delegate* unmanaged<void> Quit;
    public delegate* unmanaged<byte*, void> LoadScene;
    public delegate* unmanaged<ulong, Vector3*, ulong> Clone;
}

// Same layout as ScriptRayHit in C++.
[System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)]
internal struct NativeRayHit
{
    public ulong Id;
    public Vector3 Point;
    public Vector3 Normal;
    public float Distance;
}

internal static unsafe class Native
{
    public static NativeApi Api;

    public static byte[] Utf8(string text) => Encoding.UTF8.GetBytes(text + '\0');
}
