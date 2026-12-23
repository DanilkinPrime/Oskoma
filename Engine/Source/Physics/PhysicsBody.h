#pragma once

#include "pch.h"
#include "Core/Components/Transform.h"
#include "Collider.h"

namespace fr::Physics {
	class PhysicsBody {
	public:
		PhysicsBody(Collider* _collider, const Vec3& velocity) : colliderPtr(_collider), Velocity(velocity) {}
		PhysicsBody(Collider* _collider, Vec3& _Velocity, Vec3& _Force, float _Mass, Vec3 _Position) : Mass(_Mass), Position(_Position), Force(_Force), Velocity(_Velocity) , colliderPtr(_collider) {}
		PhysicsBody operator=(PhysicsBody other) const;

		void Inte();
		static void Test();

		Collider* GetCollider() {
			Vec3 translation = Position - OldPosition;
			OldPosition = Position;
			colliderPtr->Transform(translation);
			return colliderPtr;
		}

		float Mass;
		Vec3 Velocity;
		Vec3 Force;
		Vec3 Position;
		Vec3 OldPosition;

	private:
		// Named colliderPtr, not Collider: GCC (unlike MSVC) rejects a member
		// whose name hides its own type name ([-Wchanges-meaning]).
		Collider* colliderPtr;
	};
}
