using Oskoma;

namespace Sandbox;

// A trigger: it lights up for a moment when something rolls onto it.
public class TriggerPad : Script
{
    [Export(0, 10)] public float Brightness = 2;
    [Export(0.1f, 10)] public float Seconds = 1;
    private GameTimer? _off;

    public override void OnTriggerEnter(GameObject other)
    {
        GameObject.Glow = Brightness;
        _off?.Cancel();
        _off = Invoke(() => GameObject.Glow = 0, Seconds);
        Log.Info("Something entered the pad");
    }
}
