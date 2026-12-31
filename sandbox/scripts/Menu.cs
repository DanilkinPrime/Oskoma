using Oskoma;

namespace Sandbox;

// Scripts for UI buttons: set one as the button's "C# script" in the editor.
public class PlayButton : Script
{
    public override void OnClick() => Engine.LoadScene("main");
}

public class QuitButton : Script
{
    public override void OnClick() => Engine.Quit();
}

public class MenuButton : Script
{
    public override void OnClick() => Engine.LoadScene("menu");
}
