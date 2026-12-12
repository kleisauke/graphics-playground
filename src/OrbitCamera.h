#pragma once

#include <Magnum/Math/Quaternion.h>
#include <Magnum/SceneGraph/MatrixTransformation3D.h>

namespace GraphicsPlayground {

using namespace Magnum;

using Object3D = SceneGraph::Object<SceneGraph::MatrixTransformation3D>;

class OrbitCamera : public Object3D {
 public:
    OrbitCamera();

    void focus(Float dt, const Vector2 &cameraInput, const Vector3 &targetPoint,
               const Vector3 &upAxis);

 private:
    void updateGravityAlignment(Float dt, const Vector3 &upAxis);
    void updateFocusPoint(Float dt, const Vector3 &targetPoint);
    bool manualRotation(const Vector2 &cameraInput);
    bool automaticRotation(Float dt);

    void updateOrbitRotation();
    void constrainAngles();

    Vector3 focusPoint, previousFocusPoint;
    Vector2 orbitAngles{-45.0f, 0.0f};

    Float _timeSinceManualRotation{};

    Quaternion gravityAlignment{Math::IdentityInit};
    Quaternion orbitRotation;
};

}  // namespace GraphicsPlayground
