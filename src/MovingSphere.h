#pragma once

#include <box3d/box3d.h>

#include <Magnum/Math/Matrix4.h>

namespace GraphicsPlayground {

using namespace Magnum;

class MovingSphere {
 public:
    explicit MovingSphere(b3BodyId bodyId = b3_nullBodyId);

    void adjustVelocity(Float dt, const Matrix4 &playerInputSpace,
                        const Vector2 &playerInput,
                        const Vector3 &upAxis) const;
    void jump(const Vector3 &gravity, const Vector3 &upAxis) const;

    b3BodyId bodyId() const {
        return _bodyId;
    }

 private:
    b3BodyId _bodyId{b3_nullBodyId};
};

}  // namespace GraphicsPlayground
