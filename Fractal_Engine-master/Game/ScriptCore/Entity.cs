namespace Fractal.ScriptCore
{
    // A class (not a struct): entity.transform.Position = x needs the setter to be
    // called on the same object the getter returned, which only a reference type
    // guarantees - a struct-returning property would silently mutate a discarded copy.
    public sealed class Transform
    {
        private readonly int _entityId;

        internal Transform(int entityId) => _entityId = entityId;

        public Vector3 Position
        {
            get { InternalCalls.Transform_GetPosition(_entityId, out var pos); return pos; }
            set => InternalCalls.Transform_SetPosition(_entityId, ref value);
        }

        public Vector3 Rotation
        {
            get { InternalCalls.Transform_GetRotation(_entityId, out var rot); return rot; }
            set => InternalCalls.Transform_SetRotation(_entityId, ref value);
        }

        public Vector3 Scale
        {
            get { InternalCalls.Transform_GetScale(_entityId, out var scale); return scale; }
            set => InternalCalls.Transform_SetScale(_entityId, ref value);
        }
    }

    public class Entity
    {
        public int Id { get; }

        public Entity(int id)
        {
            Id = id;
        }

        public Transform transform => new Transform(Id);

        public bool HasComponent(string componentTypeName) => InternalCalls.Entity_HasComponent(Id, componentTypeName) != 0;

        public static Entity? FindByName(string name)
        {
            int id = InternalCalls.Entity_FindEntityByName(name);
            return id < 0 ? null : new Entity(id);
        }

        public void Destroy() => InternalCalls.Entity_Destroy(Id);

        public override bool Equals(object? obj) => obj is Entity other && other.Id == Id;
        public override int GetHashCode() => Id;
    }
}
