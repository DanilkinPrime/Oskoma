using Fractal.ScriptCore;

namespace Game
{
    /// <summary>
    /// Example script: WASD moves the entity on the XZ plane.
    /// Attach via the editor's "C# Script" component, class name "Game.PlayerController".
    /// </summary>
    public class PlayerController : ScriptableEntity
    {
        public float Speed = 5.0f;

        protected override void OnCreate()
        {
            Console.WriteLine($"[PlayerController] Created on entity {EntityId}");
        }

        protected override void OnUpdate(float deltaTime)
        {
            Vector3 position = transform.Position;

            if (Input.IsKeyDown(KeyCode.W)) position.Z -= Speed * deltaTime;
            if (Input.IsKeyDown(KeyCode.S)) position.Z += Speed * deltaTime;
            if (Input.IsKeyDown(KeyCode.A)) position.X -= Speed * deltaTime;
            if (Input.IsKeyDown(KeyCode.D)) position.X += Speed * deltaTime;

            transform.Position = position;
        }

        protected override void OnDestroy()
        {
            Console.WriteLine($"[PlayerController] Destroyed on entity {EntityId}");
        }
    }
}
