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
    public delegate* unmanaged<ulong, Vector3*, float, void> Rotate;
    public delegate* unmanaged<ulong, void> Destroy;
}

internal static unsafe class Native
{
    public static NativeApi Api;

    public static byte[] Utf8(string text) => Encoding.UTF8.GetBytes(text + '\0');
}
