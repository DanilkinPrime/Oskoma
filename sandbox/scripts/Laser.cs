using Oskoma;

namespace Sandbox;

// Press G to push whatever is in the middle of the view.
public class Laser : Script
{
    public override void OnUpdate(float deltaTime)
    {
        if (!Input.WasKeyPressed(Key.G)) return;
        if (!Physics.Raycast(Camera.Position, Camera.Forward, 100, out RaycastHit hit))
        {
            Log.Info("Laser: nothing there");
            return;
        }
        hit.GameObject.AddImpulse(Camera.Forward * 1500);
        Log.Info($"Laser hit at {hit.Distance:F1} m");
    }
}
