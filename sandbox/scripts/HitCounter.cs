using Oskoma;

namespace Sandbox;

// On a UI text. Other scripts call AddHit() directly.
public class HitCounter : Script
{
    [Export] public string Label = "Ball hits";
    private int _hits;

    public override void OnCreate() => Show();

    public void AddHit()
    {
        ++_hits;
        Show();
    }

    private void Show() => GameObject.Text = $"{Label}: {_hits}";
}
