using System.Numerics;
using Oskoma;

namespace Sandbox;

public class Spinner : Script
{
    public override void OnUpdate(float deltaTime) =>
        GameObject.Rotate(new Vector3(0, 1, 0), 90 * deltaTime);   // degrees per second
}
