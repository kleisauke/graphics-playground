#include "MovingSphere.h"

#include <Magnum/Math/Functions.h>

#include "Box3DIntegration/Converters.h"

namespace GraphicsPlayground {

constexpr Float MaxSpeed = 5.0f;
constexpr Float MaxAcceleration = 10.0f;
constexpr Float JumpHeight = 2.0f;

namespace {

Vector3 projectedDirectionOntoNormalized(Vector3 direction, Vector3 normal) {
    return direction - direction.projectedOntoNormalized(normal);
}

/* Returns a copy of vector with its length clamped to maxLength */
Vector2 clampLength(Vector2 vector, Float maxLength) {
    Float dot = vector.dot();
    if (dot > maxLength * maxLength) {
        Float length = std::sqrt(dot);
        return vector * (maxLength / length);
    }

    return vector;
}

}  // namespace

MovingSphere::MovingSphere(b3BodyId bodyId) : _bodyId{bodyId} {}

void MovingSphere::adjustVelocity(Float dt, const Matrix4 &playerInputSpace,
                                  const Vector2 &playerInput,
                                  const Vector3 &upAxis) const {
    Float acceleration = MaxAcceleration;
    Float speed = MaxSpeed;

    Vector3 velocity{b3Body_GetLinearVelocity(_bodyId)};

    Vector3 xAxis =
        projectedDirectionOntoNormalized(playerInputSpace.right(), upAxis);
    Vector3 zAxis =
        projectedDirectionOntoNormalized(playerInputSpace.backward(), upAxis);

    Vector2 adjustment{playerInput.x() * speed - Math::dot(velocity, xAxis),
                       playerInput.y() * speed - Math::dot(velocity, zAxis)};
    adjustment = clampLength(adjustment, acceleration * dt);
    velocity += xAxis * adjustment.x() + zAxis * adjustment.y();

    b3Body_SetLinearVelocity(_bodyId, static_cast<b3Vec3>(velocity));
}

void MovingSphere::jump(const Vector3 &gravity, const Vector3 &upAxis) const {
    Vector3 jumpDirection = upAxis;
    Float jumpSpeed = std::sqrt(2.0f * gravity.length() * JumpHeight);

    Vector3 velocity{b3Body_GetLinearVelocity(_bodyId)};
    Float alignedSpeed = Math::dot(velocity, jumpDirection);

    Float velocityChange = Math::max(jumpSpeed - alignedSpeed, 0.0f);
    Vector3 impulse =
        jumpDirection * (b3Body_GetMass(_bodyId) * velocityChange);

    b3Body_ApplyLinearImpulseToCenter(_bodyId, static_cast<b3Vec3>(impulse),
                                      true);
}

}  // namespace GraphicsPlayground
