using System.Numerics;
using Oskoma;

namespace Sandbox;

// Roll with I J K L, jump with H. It flashes when it hits something hard.
public class Ball : Script
{
    private const float Push = 2500.0f;   // newtons
    private float _flash;
    private int _hits;

    public override void OnUpdate(float deltaTime)
    {
        var direction = Vector3.Zero;
        if (Input.IsKeyDown(Key.I)) direction.Z -= 1;
        if (Input.IsKeyDown(Key.K)) direction.Z += 1;
        if (Input.IsKeyDown(Key.J)) direction.X -= 1;
        if (Input.IsKeyDown(Key.L)) direction.X += 1;
        if (direction != Vector3.Zero)
            GameObject.AddForce(Vector3.Normalize(direction) * Push);

        // Jump only when a short ray downwards finds ground.
        float radius = GameObject.Scale.X / 2;
        if (Input.WasKeyPressed(Key.H) &&
            Physics.Raycast(GameObject.Position, -Vector3.UnitY, radius + 0.1f, out _, ignore: GameObject))
        {
            Vector3 v = GameObject.Velocity;
            GameObject.Velocity = new Vector3(v.X, 7, v.Z);
        }

        _flash = MathF.Max(_flash - deltaTime * 6, 0);
        GameObject.Glow = _flash;
    }

    public override void OnCollision(GameObject other, float speed)
    {
        if (speed <= 3) return;
        _flash = 3;
        // Show the count in the UI text called "Hits", if the scene has one.
        if (GameObject.Find("Hits") is { } label) label.Text = $"Ball hits: {++_hits}";
    }
}
