namespace Fractal.ScriptCore
{
    /// <summary>
    /// Base class for every user game script. Create a C# class in Game/Scripts that
    /// derives from this, override the lifecycle methods you need, and attach it to
    /// an entity in the editor via the "C# Script" component (set the class name to
    /// the full type name, e.g. "Game.PlayerController").
    /// </summary>
    public abstract class ScriptableEntity
    {
        public int EntityId { get; internal set; } = -1;

        private Entity? _entity;
        public Entity entity => _entity ??= new Entity(EntityId);

        public Transform transform => entity.transform;

        protected virtual void OnCreate() { }
        protected virtual void OnUpdate(float deltaTime) { }
        protected virtual void OnDestroy() { }

        internal void InvokeOnCreate() => OnCreate();
        internal void InvokeOnUpdate(float deltaTime) => OnUpdate(deltaTime);
        internal void InvokeOnDestroy() => OnDestroy();
    }
}
