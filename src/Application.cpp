#include "GravityBox.h"
#include "MovingSphere.h"
#include "OrbitCamera.h"

#include <Corrade/Containers/GrowableArray.h>

#include <Magnum/GL/Buffer.h>
#include <Magnum/GL/DefaultFramebuffer.h>
#include <Magnum/GL/Mesh.h>
#include <Magnum/GL/Renderer.h>
#include <Magnum/Math/Color.h>
#include <Magnum/Math/Matrix4.h>
#include <Magnum/Math/Quaternion.h>
#include <Magnum/Math/Time.h>
#include <Magnum/MeshTools/Compile.h>
#include <Magnum/MeshTools/Transform.h>
#include <Magnum/Timeline.h>
#include <Magnum/Trade/MeshData.h>
#ifdef CORRADE_TARGET_EMSCRIPTEN
#include <Magnum/Platform/EmscriptenApplication.h>
#else
#include <Magnum/Platform/Sdl2Application.h>
#endif
#include <Magnum/ImGuiIntegration/Context.hpp>
#include <Magnum/Primitives/Cube.h>
#include <Magnum/Primitives/UVSphere.h>
#include <Magnum/SceneGraph/Camera.h>
#include <Magnum/Shaders/PhongGL.h>

#include <box3d/box3d.h>
#include <thread>

#include "Box3DIntegration/Converters.h"
#include "Box3DIntegration/DebugDraw.h"

namespace GraphicsPlayground {

using namespace Magnum;
using namespace Math::Literals;

constexpr Int BoxGridSize = 2;

constexpr Float BoxHalfExtent = 0.5f;
constexpr Float SphereRadius = 0.5f;
constexpr Float GroundHalfExtent = 4.0f;

constexpr Float BoxMass = 0.5f;
constexpr Float BoxDensity =
    BoxMass / (8.0f * BoxHalfExtent * BoxHalfExtent * BoxHalfExtent);

constexpr Float SphereMass = 5.0f;
constexpr Float SphereVolume = (4.0f / 3.0f) * Constants::pi() * SphereRadius *
                               SphereRadius * SphereRadius;
constexpr Float SphereDensity = SphereMass / SphereVolume;

constexpr Float BoxFriction = 0.5f;
constexpr Float SphereFriction = 1.0f;
constexpr Float SphereRollingResistance = 0.1f;

constexpr Float BoxRestitution = 0.0f;
constexpr Float SphereRestitution = 0.0f;

constexpr Float MaxBodySimDistance = 100.0f;
constexpr Float FixedSimulationDt = 1.0f / 60.0f;
constexpr Int MaxSimulationStepsPerFrame = 4;

namespace {

struct InstanceData {
    Matrix4 transformationMatrix;
    Matrix3x3 normalMatrix;
    Color3 color;
};

struct Body {
    b3BodyId id;
    Float scale;
    Color3 color;
    bool isBox;
};

b3BodyId createBody(const b3WorldId worldId, const bool isStatic,
                    const Vector3 &position, const bool customGravity = false) {
    b3BodyDef bodyDef = b3DefaultBodyDef();
    bodyDef.type = isStatic ? b3_staticBody : b3_dynamicBody;
    bodyDef.position = static_cast<b3Pos>(position);
    if (customGravity) {
        bodyDef.gravityScale = 0.0f;
        bodyDef.enableSleep = false;
    }

    return b3CreateBody(worldId, &bodyDef);
}

b3BodyId addBox(Containers::Array<Body> &bodies, const b3WorldId worldId,
                const b3BoxHull &boxHull, const Float halfExtent,
                const Color3 &color, const bool isStatic = false,
                const Vector3 &position = {}) {
    b3BodyId bodyId = createBody(worldId, isStatic, position);
    if (!b3Body_IsValid(bodyId))
        return b3_nullBodyId;

    b3ShapeDef shapeDef = b3DefaultShapeDef();
    if (!isStatic)
        shapeDef.density = BoxDensity;
    shapeDef.baseMaterial.friction = BoxFriction;
    shapeDef.baseMaterial.restitution = BoxRestitution;

    b3CreateHullShape(bodyId, &shapeDef, &boxHull.base);

    arrayAppend(bodies, InPlaceInit, bodyId, halfExtent, color, true);
    return bodyId;
}

b3BodyId addSphere(Containers::Array<Body> &bodies, const b3WorldId worldId,
                   const Float radius, const Color3 &color,
                   const Vector3 &position = {},
                   const bool customGravity = false) {
    b3BodyId bodyId = createBody(worldId, false, position, customGravity);
    if (!b3Body_IsValid(bodyId))
        return b3_nullBodyId;

    b3ShapeDef shapeDef = b3DefaultShapeDef();
    shapeDef.density = SphereDensity;
    shapeDef.baseMaterial.friction = SphereFriction;
    shapeDef.baseMaterial.restitution = SphereRestitution;
    shapeDef.baseMaterial.rollingResistance = SphereRollingResistance;

    b3Sphere sphere{{0.0f, 0.0f, 0.0f}, radius};
    b3CreateSphereShape(bodyId, &shapeDef, &sphere);

    arrayAppend(bodies, InPlaceInit, bodyId, radius, color, false);
    return bodyId;
}

}  // namespace

class Application : public Platform::Application {
 public:
    explicit Application(const Arguments &arguments);
    ~Application();

 private:
    void viewportEvent(ViewportEvent &event) override;
    void keyPressEvent(KeyEvent &event) override;
    void keyReleaseEvent(KeyEvent &event) override;
    void pointerPressEvent(PointerEvent &event) override;
    void pointerReleaseEvent(PointerEvent &event) override;
    void pointerMoveEvent(PointerMoveEvent &event) override;
    void scrollEvent(ScrollEvent &event) override;
    void textInputEvent(TextInputEvent &event) override;
    void drawEvent() override;
    void showMenu();

    bool handleMovementKey(Key key, bool pressed);

    bool _moveForward{};
    bool _moveBackward{};
    bool _moveLeft{};
    bool _moveRight{};

    ImGuiIntegration::Context _imgui{NoCreate};

    Color4 _clearColor{0x000000ff_rgbaf};

    GL::Mesh _box{NoCreate}, _sphere{NoCreate};
    GL::Buffer _boxInstanceBuffer{NoCreate}, _sphereInstanceBuffer{NoCreate};
    Shaders::PhongGL _shader{NoCreate};
    Box3DIntegration::DebugDraw _debugDraw{NoCreate};
    Containers::Array<InstanceData> _boxInstanceData, _sphereInstanceData;
    Containers::Array<Body> _bodies;

    /* Box3D world */
    b3WorldId _worldId{b3_nullWorldId};
    b3BoxHull _boxHull;
    b3BoxHull _groundHull;
    Float _simulationAccumulator{};

    OrbitCamera _orbitCamera;
    SceneGraph::Camera3D _camera{_orbitCamera};
    Timeline _timeline;

    MovingSphere _ball;
    Vector2 _playerInput{};
    Vector2 _cameraInput{};
    Vector3 _upAxis{Vector3::yAxis()};

    bool _desiredJump{false};

    GravityBox _gravityBox{19.62f, Vector3{4.0f, 4.0f, 4.0f}, 0.0f, 0.0f, 8.0f,
                           12.0f};

    bool _showMenu{false}, _drawCubes{true}, _drawDebug{true};
};

Application::Application(const Arguments &arguments)
    : Platform::Application(arguments, NoCreate) {
    /* Try 8x MSAA, fall back to zero samples if not possible. Enable only 2x
       MSAA if we have enough DPI. */
    {
        const Vector2 dpiScaling = this->dpiScaling({});
        Configuration conf;
        conf.setTitle("Graphics playground")
            .setSize(conf.size(), dpiScaling)
            .setWindowFlags(WindowFlag::Resizable);
        GLConfiguration glConf;
        glConf.setSampleCount(dpiScaling.max() < 2.0f ? 8 : 2);
        if (!tryCreate(conf, glConf))
            create(conf, glConf.setSampleCount(0));
    }

    /* Setup ImGui */
    ImGui::CreateContext();

    /* Disable file-system access for Emscripten, this prevents opening/writing
       the imgui.ini file */
#ifdef CORRADE_TARGET_EMSCRIPTEN
    ImGui::GetIO().IniFilename = nullptr;
#endif

    /* Setup ImGui style */
    ImGui::StyleColorsDark();

    _imgui = ImGuiIntegration::Context(*ImGui::GetCurrentContext(),
                                       Vector2{windowSize()} / dpiScaling(),
                                       windowSize(), framebufferSize());

    /* Set up proper blending to be used by ImGui */
    GL::Renderer::setBlendFunction(
        GL::Renderer::BlendFunction::SourceAlpha,
        GL::Renderer::BlendFunction::OneMinusSourceAlpha);

    /* Camera setup */
    _camera.setAspectRatioPolicy(SceneGraph::AspectRatioPolicy::Extend)
        .setProjectionMatrix(
            Matrix4::perspectiveProjection(60.0_degf, 1.0f, 0.3f, 100.0f))
        .setViewport(GL::defaultFramebuffer.viewport().size());

    /* Create an instanced shader */
    _shader = Shaders::PhongGL{Shaders::PhongGL::Configuration{}.setFlags(
        Shaders::PhongGL::Flag::VertexColor |
        Shaders::PhongGL::Flag::InstancedTransformation)};
    _shader.setAmbientColor(0x111111_rgbf)
        .setSpecularColor(0x330000_rgbf)
        .setLightPositions({{10.0f, 15.0f, 5.0f, 0.0f}});

    /* Box and sphere mesh, with an (initially empty) instance buffer */
    _box = MeshTools::compile(Primitives::cubeSolid());
    _sphere = MeshTools::compile(Primitives::uvSphereSolid(16, 32));
    _boxInstanceBuffer = GL::Buffer{};
    _sphereInstanceBuffer = GL::Buffer{};
    _box.addVertexBufferInstanced(
        _boxInstanceBuffer, 1, 0, Shaders::PhongGL::TransformationMatrix{},
        Shaders::PhongGL::NormalMatrix{}, Shaders::PhongGL::Color3{});
    _sphere.addVertexBufferInstanced(
        _sphereInstanceBuffer, 1, 0, Shaders::PhongGL::TransformationMatrix{},
        Shaders::PhongGL::NormalMatrix{}, Shaders::PhongGL::Color3{});

    /* Setup the renderer so we can draw the debug lines on top */
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
    GL::Renderer::enable(GL::Renderer::Feature::PolygonOffsetFill);
    GL::Renderer::setPolygonOffset(2.0f, 0.5f);

    /* Box3D setup */
    b3WorldDef worldDef = b3DefaultWorldDef();
    worldDef.gravity = {0.0f, -9.81f, 0.0f};
#if defined(CORRADE_TARGET_EMSCRIPTEN) && !defined(__EMSCRIPTEN_PTHREADS__)
    worldDef.workerCount = 1;
#else
    unsigned int concurrency = std::thread::hardware_concurrency();
    worldDef.workerCount = concurrency > 1 ? concurrency - 1 : 1;
#endif
    worldDef.enableSleep = true;
    _worldId = b3CreateWorld(&worldDef);

    _debugDraw.create();

    /* Precompute collision shapes */
    _boxHull = b3MakeBoxHull(BoxHalfExtent, BoxHalfExtent, BoxHalfExtent);
    _groundHull =
        b3MakeBoxHull(GroundHalfExtent, GroundHalfExtent, GroundHalfExtent);

    /* Create the ground */
    addBox(_bodies, _worldId, _groundHull, GroundHalfExtent, 0xffffff_rgbf,
           true);

    /* Create boxes with random colors */
    Deg hue = 42.0_degf;
    for (Int i = 0; i != BoxGridSize; ++i) {
        for (Int j = 0; j != BoxGridSize; ++j) {
            for (Int k = 0; k != BoxGridSize; ++k) {
                Vector3 position{static_cast<Float>(i) - BoxGridSize,
                                 static_cast<Float>(j) + GroundHalfExtent +
                                     BoxHalfExtent,
                                 static_cast<Float>(k) - BoxGridSize};
                addBox(_bodies, _worldId, _boxHull, BoxHalfExtent,
                       Color3::fromHsv({hue += 137.5_degf, 0.75f, 0.9f}), false,
                       position);
            }
        }
    }

    _ball = MovingSphere{
        addSphere(_bodies, _worldId, SphereRadius, 0x220000_rgbf,
                  {0.0f, GroundHalfExtent + SphereRadius, 0.0f}, true)};

    /* Start the timer, loop at 60 Hz max */
#ifndef CORRADE_TARGET_EMSCRIPTEN
    setSwapInterval(1);
    setMinimalLoopPeriod(16.0_msec);
#endif
    _timeline.start();
}

Application::~Application() {
    if (b3World_IsValid(_worldId))
        b3DestroyWorld(_worldId);
}

void Application::viewportEvent(ViewportEvent &event) {
    /* Resize the main framebuffer */
    GL::defaultFramebuffer.setViewport({{}, event.framebufferSize()});

    /* Relayout ImGui */
    _imgui.relayout(Vector2{event.windowSize()} / event.dpiScaling(),
                    event.windowSize(), event.framebufferSize());

    /* Recompute the camera's projection matrix */
    _camera.setViewport(event.framebufferSize());
}

void Application::drawEvent() {
    GL::defaultFramebuffer.clear(GL::FramebufferClear::Color |
                                 GL::FramebufferClear::Depth);
    _imgui.newFrame();

    /* Enable text input, if needed */
    if (ImGui::GetIO().WantTextInput && !isTextInputActive())
        startTextInput();
    else if (!ImGui::GetIO().WantTextInput && isTextInputActive())
        stopTextInput();

    /* Advance physics using a fixed timestep */
    Float frameDt = Math::max(0.0f, _timeline.previousFrameDuration());
    _simulationAccumulator =
        Math::min(_simulationAccumulator + frameDt,
                  FixedSimulationDt * MaxSimulationStepsPerFrame);

    b3BodyId bodyId = _ball.bodyId();

    while (_simulationAccumulator >= FixedSimulationDt) {
        /* Get position of the sphere */
        Vector3 spherePosition{b3Body_GetPosition(bodyId)};

        /* Get gravity and up-pointing vector */
        Vector3 gravity = _gravityBox.getGravity(spherePosition, &_upAxis);

        /* Set gravity of the sphere */
        Float mass = b3Body_GetMass(bodyId);
        b3Body_ApplyForceToCenter(bodyId, static_cast<b3Vec3>(gravity * mass),
                                  true);

        /* Adjust velocity of the sphere */
        _ball.adjustVelocity(FixedSimulationDt,
                             _orbitCamera.transformationMatrix(), _playerInput,
                             _upAxis);

        /* Jump if needed */
        if (_desiredJump) {
            _desiredJump = false;
            _ball.jump(gravity, _upAxis);
        }

        b3World_Step(_worldId, FixedSimulationDt, 4);
        _simulationAccumulator -= FixedSimulationDt;
    }

    /* Get the position after the physics update */
    Vector3 spherePosition{b3Body_GetPosition(bodyId)};
    _gravityBox.getGravity(spherePosition, &_upAxis);

    /* Keep the camera focused on the sphere */
    _orbitCamera.focus(frameDt, _cameraInput, spherePosition, _upAxis);
    _cameraInput = {};

    if (_drawCubes) {
        /* Populate instance data with transformations and colors */
        arrayClear(_boxInstanceData);
        arrayClear(_sphereInstanceData);
    }

    if (_drawDebug)
        _debugDraw.setTransformationProjectionMatrix(
            _camera.projectionMatrix() * _camera.cameraMatrix());

    /* Single pass over the Box3D bodies */
    for (std::size_t i = 0; i != _bodies.size();) {
        Body &body = _bodies[i];

        Matrix4 transformation =
            Matrix4::from(Quaternion{b3Body_GetRotation(body.id)}.toMatrix(),
                          Vector3{b3Body_GetPosition(body.id)});

        /* Remove any objects which are far away from the origin */
        Vector3 pos = transformation.translation();
        if (body.isBox && pos.dot() > MaxBodySimDistance * MaxBodySimDistance) {
            b3DestroyBody(body.id);
            arrayRemoveUnordered(_bodies, i);
            continue;
        }

        if (_drawCubes) {
            Matrix4 t = _camera.cameraMatrix() * transformation *
                        Matrix4::scaling(Vector3{body.scale});
            arrayAppend(body.isBox ? _boxInstanceData : _sphereInstanceData,
                        InPlaceInit, t, t.normalMatrix(), body.color);
        }

        if (_drawDebug) {
            _debugDraw.drawAxes(transformation, 0.6f);

            if (body.isBox)
                _debugDraw.drawWireframeBox(transformation,
                                            Vector3{body.scale});
            else
                _debugDraw.drawWireframeSphere(transformation, body.scale);
        }

        ++i;
    }

    if (_drawCubes) {
        _shader.setProjectionMatrix(_camera.projectionMatrix());

        /* Upload instance data to the GPU (orphaning the previous buffer
           contents) and draw all cubes in one call, and all spheres (if any)
           in another call */
        _boxInstanceBuffer.setData(_boxInstanceData,
                                   GL::BufferUsage::DynamicDraw);
        _box.setInstanceCount(_boxInstanceData.size());
        _shader.draw(_box);

        _sphereInstanceBuffer.setData(_sphereInstanceData,
                                      GL::BufferUsage::DynamicDraw);
        _sphere.setInstanceCount(_sphereInstanceData.size());
        _shader.draw(_sphere);
    }

    /* Debug draw */
    if (_drawDebug) {
        b3DebugDraw draw = _debugDraw.debugDraw();
        draw.drawShapes = false;
        b3World_Draw(_worldId, &draw, UINT64_MAX);
        _debugDraw.flush();
    }

    /* Menu for parameters */
    if (_showMenu)
        showMenu();

    /* Update application cursor */
    _imgui.updateApplicationCursor(*this);

    /* Render ImGui window */
    {
        GL::Renderer::enable(GL::Renderer::Feature::Blending);
        GL::Renderer::disable(GL::Renderer::Feature::FaceCulling);
        GL::Renderer::disable(GL::Renderer::Feature::DepthTest);
        GL::Renderer::enable(GL::Renderer::Feature::ScissorTest);

        _imgui.drawFrame();

        GL::Renderer::disable(GL::Renderer::Feature::ScissorTest);
        GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
        GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
        GL::Renderer::disable(GL::Renderer::Feature::Blending);
    }

    swapBuffers();
    _timeline.nextFrame();
    redraw();
}

bool Application::handleMovementKey(Key key, bool pressed) {
    /* clang-format off */
    switch (key) {
        case Key::Up:    case Key::W: _moveForward  = pressed; break;
        case Key::Down:  case Key::S: _moveBackward = pressed; break;
        case Key::Left:  case Key::A: _moveLeft     = pressed; break;
        case Key::Right: case Key::D: _moveRight    = pressed; break;
        default: return false;
    }
    /* clang-format on */

    Vector2 input{
        static_cast<Float>(_moveRight) - static_cast<Float>(_moveLeft),
        static_cast<Float>(_moveBackward) - static_cast<Float>(_moveForward)};

    /* Normalize diagonal movement */
    if (input.dot() > 1.0f)
        input = input.normalized();

    _playerInput = input;
    return true;
}

void Application::keyPressEvent(KeyEvent &event) {
    if (_imgui.handleKeyPressEvent(event) ||
        ImGui::GetIO().WantCaptureKeyboard) {
        event.setAccepted();
        return;
    }

    /* Movement */
    if (!handleMovementKey(event.key(), true)) {
        if (event.key() == Key::Space) {
            /* TODO(kleisauke): Fix jump behavior */
            /*_desiredJump = true;*/
        } else if (event.key() == Key::F10) { /* Show menu */
            _showMenu ^= true;
        } else {
            return;
        }
    }

    event.setAccepted();
}

void Application::keyReleaseEvent(KeyEvent &event) {
    bool imguiHandled = _imgui.handleKeyReleaseEvent(event);
    bool movementChanged = handleMovementKey(event.key(), false);

    if (movementChanged || event.key() == Key::Space || imguiHandled ||
        ImGui::GetIO().WantCaptureKeyboard)
        event.setAccepted();
}

void Application::pointerPressEvent(PointerEvent &event) {
    if (_imgui.handlePointerPressEvent(event))
        event.setAccepted();
}

void Application::pointerReleaseEvent(PointerEvent &event) {
    if (_imgui.handlePointerReleaseEvent(event))
        event.setAccepted();
}

void Application::pointerMoveEvent(PointerMoveEvent &event) {
    if (_imgui.handlePointerMoveEvent(event)) {
        event.setAccepted();
        return;
    }

    Vector2 delta = event.relativePosition();
    _cameraInput += {delta.y(), delta.x()};

    event.setAccepted();
}

void Application::scrollEvent(ScrollEvent &event) {
    const Float delta = event.offset().y();
    if (Math::abs(delta) < 1.0e-2f)
        return;

    if (_imgui.handleScrollEvent(event))
        /* Prevent scrolling the page */
        event.setAccepted();
}

void Application::textInputEvent(TextInputEvent &event) {
    if (_imgui.handleTextInputEvent(event))
        event.setAccepted();
}

void Application::showMenu() {
    ImGui::SetNextWindowPos({10.0f, 10.0f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.5f);
    ImGui::Begin("Options", nullptr);

    /* General information */
    ImGui::Text("Hide/show menu: F10");
    ImGui::Text("Rendering: %3.2f FPS",
                static_cast<Double>(ImGui::GetIO().Framerate));
    ImGui::Spacing();
    ImGui::Separator();

    /* Rendering parameters */
    if (ImGui::TreeNodeEx("Rendering", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::PushID("Rendering");
        if (ImGui::ColorEdit3("Clear Color", _clearColor.data()))
            GL::Renderer::setClearColor(_clearColor);
        ImGui::Checkbox("Draw cubes", &_drawCubes);
        ImGui::Checkbox("Draw debug", &_drawDebug);
        ImGui::PopID();
        ImGui::TreePop();
    }

    ImGui::End();
}

}  // namespace GraphicsPlayground

MAGNUM_APPLICATION_MAIN(GraphicsPlayground::Application)
