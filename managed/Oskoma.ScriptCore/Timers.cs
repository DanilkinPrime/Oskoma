using System.Collections;

namespace Oskoma;

/// <summary>Yield this from a coroutine to pause it.</summary>
public readonly record struct WaitForSeconds(float Seconds);

/// <summary>A delayed or repeating action. Cancel() stops it.</summary>
public sealed class GameTimer
{
    internal float Left;
    internal float Interval = -1;   // negative: runs once
    internal Action<GameTimer> Action = null!;
    public bool Done { get; internal set; }
    public void Cancel() => Done = true;
}

// Timers belong to their script, so they stop when the object is destroyed,
// the scene changes or the code is reloaded.
public abstract partial class Script
{
    private readonly List<GameTimer> _timers = new();

    /// <summary>Runs an action once, after a delay.</summary>
    public GameTimer Invoke(Action action, float seconds) => Add(seconds, -1, _ => action());

    /// <summary>Runs an action after a delay, then every interval seconds.</summary>
    public GameTimer InvokeRepeating(Action action, float delay, float interval) =>
        Add(delay, Math.Max(interval, 0), _ => action());

    /// <summary>
    /// Runs a method that can pause: yield return new WaitForSeconds(2), or
    /// yield return null to wait one frame.
    /// </summary>
    public GameTimer StartCoroutine(IEnumerator routine) => Add(0, 0, timer =>
    {
        if (!routine.MoveNext()) timer.Cancel();
        else timer.Interval = routine.Current is WaitForSeconds wait ? Math.Max(wait.Seconds, 0) : 0;
    });

    private GameTimer Add(float delay, float interval, Action<GameTimer> action)
    {
        var timer = new GameTimer { Left = delay, Interval = interval, Action = action };
        _timers.Add(timer);
        return timer;
    }

    internal void Tick(float deltaTime)
    {
        int count = _timers.Count;   // timers started now wait for the next frame
        for (int i = 0; i < count && GameObject.Exists; ++i)
        {
            GameTimer timer = _timers[i];
            if (timer.Done || (timer.Left -= deltaTime) > 0) continue;
            timer.Action(timer);
            if (timer.Interval < 0) timer.Done = true;
            else timer.Left = Math.Max(timer.Left + timer.Interval, 0);
        }
        _timers.RemoveAll(t => t.Done);
    }
}
