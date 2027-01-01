using System.Numerics;
using Oskoma;

namespace Sandbox;

// Moves the sprite with the arrow keys. Edit and save while the game runs.
public class Player : Script
{
    [Export(0, 1000)] public float Speed = 300.0f;   // pixels per second

    public override void OnCreate() => Log.Info("Player created");

    public override void OnUpdate(float deltaTime)
    {
        var direction = Vector3.Zero;
        if (Input.IsKeyDown(Key.Right)) direction.X += 1;
        if (Input.IsKeyDown(Key.Left)) direction.X -= 1;
        if (Input.IsKeyDown(Key.Up)) direction.Y += 1;
        if (Input.IsKeyDown(Key.Down)) direction.Y -= 1;

        if (direction != Vector3.Zero)
            GameObject.Position += Vector3.Normalize(direction) * Speed * deltaTime;
    }
}
