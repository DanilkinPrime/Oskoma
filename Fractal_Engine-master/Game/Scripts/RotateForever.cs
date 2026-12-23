using Fractal.ScriptCore;

namespace Game
{
    /// <summary>Example script: spins the entity around Y. Class name "Game.RotateForever".</summary>
    public class RotateForever : ScriptableEntity
    {
        public float DegreesPerSecond = 45.0f;

        protected override void OnUpdate(float deltaTime)
        {
            Vector3 rotation = transform.Rotation;
            rotation.Y += DegreesPerSecond * deltaTime;
            transform.Rotation = rotation;
        }
    }
}
