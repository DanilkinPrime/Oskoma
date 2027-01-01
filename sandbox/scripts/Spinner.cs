using System.Numerics;
using Oskoma;

namespace Sandbox;

public class Spinner : Script
{
    [Export(-360, 360)] public float DegreesPerSecond = 90;

    public override void OnUpdate(float deltaTime) =>
        GameObject.Rotate(new Vector3(0, 1, 0), DegreesPerSecond * deltaTime);
}
