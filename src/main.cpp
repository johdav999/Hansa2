#include "engine/desktop.hpp"
#include "engine/light_component.hpp"
#include "engine/mesh_component.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace engine;

constexpr InputActionId resetRoute = 100;
constexpr Vec2 westPier{-6.5f, 4.0f};
constexpr Vec2 eastPier{6.5f, -4.0f};
constexpr float dockRadius = 1.45f;

enum class Delivery { AwaitingCargo, InTransit, Complete };

struct Voyage {
    Vec2 position{0, 6};
    float heading = 0;
    Delivery delivery = Delivery::AwaitingCargo;

    void steer(Vec2 direction, float seconds) {
        const float length = std::hypot(direction.x, direction.y);
        if (length < .001f || seconds <= 0) return;
        const float speed = 5.5f / std::max(length, 1.f);
        position.x = std::clamp(position.x + direction.x * speed * seconds, -7.25f, 7.25f);
        position.y = std::clamp(position.y + direction.y * speed * seconds, -8.f, 8.f);
        heading = std::atan2(direction.x, direction.y);
    }

    void trade() {
        const auto closeTo = [this](Vec2 pier) {
            return std::hypot(position.x - pier.x, position.y - pier.y) <= dockRadius;
        };
        if (delivery == Delivery::AwaitingCargo && closeTo(westPier)) {
            delivery = Delivery::InTransit;
        } else if (delivery == Delivery::InTransit && closeTo(eastPier)) {
            delivery = Delivery::Complete;
        }
    }
};

class Harbor {
public:
    explicit Harbor(DesktopHost& host) {
        auto scene = std::make_unique<Scene>("The harbor");
        scene->ambient = {.27f, .33f, .39f};
        auto& sun = scene->spawn("Late sun").addComponent<LightComponent>("Late sun", LightType::Directional);
        sun.direction = {-.55f, -1.f, -.27f};
        sun.color = {1.f, .87f, .72f};
        sun.intensity = 2.0f;
        sun.shadow.enabled = true;

        auto& camera = scene->spawn("Harbor camera").addComponent<CameraComponent>();
        camera.transform.position = {0, 27, 19};
        camera.lookAt({0, 0, 0});
        camera.setOrthographic(24, .1f, 100);

        auto& tide = box(scene->spawn("Water"), {0, -.38f, 0}, {80, .70f, 64}, {.028f, .16f, .23f});
        tide.castsShadow = false;
        for (int i = 0; i < 55; ++i) {
            const float x = static_cast<float>((i * 71) % 237) / 10.f - 11.8f;
            const float z = static_cast<float>((i * 49) % 279) / 10.f - 13.9f;
            auto& glint = box(scene->spawn("Water streak"), {x, -.014f, z},
                              {.45f + static_cast<float>(i % 6) * .20f, .007f, .036f},
                              i % 4 ? Vec3{.052f, .24f, .31f} : Vec3{.11f, .35f, .39f},
                              MaterialShader::Unlit);
            glint.castsShadow = false;
        }

        buildQuay(*scene, -1.f, westPier);
        buildQuay(*scene, 1.f, eastPier);

        auto& ship = scene->spawn("Trading boat");
        ship_ = &ship;
        box(ship, {0, .18f, 0}, {.82f, .36f, 1.64f}, {.17f, .069f, .032f});
        auto& bow = box(ship, {0, .17f, .85f}, {.55f, .34f, .55f}, {.17f, .069f, .032f});
        bow.transform.rotation.y = pi / 4;
        box(ship, {0, .38f, .02f}, {.72f, .10f, 1.46f}, {.46f, .24f, .10f});
        box(ship, {0, .93f, .09f}, {.075f, 1.26f, .075f}, {.22f, .11f, .048f});
        box(ship, {0, 1.09f, .13f}, {.91f, .68f, .055f}, {.89f, .75f, .48f});
        box(ship, {0, 1.05f, .167f}, {.91f, .15f, .014f}, {.57f, .082f, .039f});
        cargo_ = &box(ship, {0, .53f, -.46f}, {.45f, .26f, .38f}, {.82f, .36f, .10f});

        auto& gui = host.gui();
        const DesktopFiles files;
        gui.setFont(GuiFont::loadTrustedTrueType(files.readAsset("fonts/NotoSans-Regular.ttf"), 18));
        auto& panel = gui.root().add<Panel>();
        panel.setPosition({16, 16});
        panel.setSize({390, 109});
        panel.style.background = {.042f, .067f, .083f, .94f};
        panel.style.border = {.28f, .40f, .42f, 1.f};
        auto& title = panel.add<TextLabel>("HANSA 2  /  HARBOR RUN");
        title.style.foreground = {1.f, .81f, .50f, 1.f};
        title.setPosition({14, 9});
        title.setSize({360, 23});
        objective_ = &panel.add<TextLabel>();
        objective_->setPosition({14, 38});
        objective_->setSize({360, 24});
        auto& controls = panel.add<TextLabel>("WASD / arrows: sail    E: trade    R: restart");
        controls.setPosition({14, 69});
        controls.setSize({360, 24});

        const auto bind = [](DesktopControl key, InputActionId action, Vec2 value = {1, 0}) {
            return InputBinding{1, controlId(key), action, value};
        };
        const std::array bindings{
            bind(DesktopControl::A, InputActions::Move, {-1, 0}),
            bind(DesktopControl::D, InputActions::Move, {1, 0}),
            bind(DesktopControl::W, InputActions::Move, {0, -1}),
            bind(DesktopControl::S, InputActions::Move, {0, 1}),
            bind(DesktopControl::Left, InputActions::Move, {-1, 0}),
            bind(DesktopControl::Right, InputActions::Move, {1, 0}),
            bind(DesktopControl::Up, InputActions::Move, {0, -1}),
            bind(DesktopControl::Down, InputActions::Move, {0, 1}),
            bind(DesktopControl::E, InputActions::Interact),
            bind(DesktopControl::R, resetRoute),
        };
        const InputContext gameplay{1};
        host.bindings().setBindings(bindings);
        host.bindings().setContexts({&gameplay, 1});

        updatePresentation();
        const DesktopView view{camera.id()};
        auto& app = host.application();
        const auto id = app.loadScene(std::move(scene));
        host.setViews(id, {&view, 1});
        app.start(id);
    }

    ApplicationFrameCallbacks callbacks() {
        ApplicationFrameCallbacks frame;
        frame.input = [this](Scene&, const InputSystem& input, const ApplicationFrame&) {
            direction_ = input.action(InputActions::Move).value;
            tradeRequested_ = input.action(InputActions::Interact).pressed;
            resetRequested_ = input.action(resetRoute).pressed;
        };
        frame.simulate = [this](Scene&, const ApplicationFrame& time) {
            if (resetRequested_) {
                voyage_ = {};
            } else {
                voyage_.steer(direction_, static_cast<float>(time.simulation.delta));
                if (tradeRequested_) voyage_.trade();
            }
            updatePresentation();
        };
        return frame;
    }

    const Voyage& voyage() const { return voyage_; }

private:
    MeshComponent& box(Actor& parent, Vec3 position, Vec3 size, Vec3 color,
                       MaterialShader shader = MaterialShader::Pbr) {
        auto& part = parent.addComponent<MeshComponent>("Harbor geometry", cube_);
        part.transform.position = position;
        part.transform.scale = size;
        part.color = {1, 1, 1};
        auto material = std::make_shared<Material>();
        material->baseColor = color;
        material->roughness = .88f;
        material->shader = shader;
        part.setMaterial(0, MaterialInstance{std::move(material)});
        return part;
    }

    void buildQuay(Scene& scene, float side, Vec2 pier) {
        auto& quay = scene.spawn(side < 0 ? "West quay" : "East quay");
        box(quay, {side * 15.f, .14f, 0}, {14.f, .95f, 30.f}, {.25f, .25f, .22f});
        box(quay, {side * 15.f, .66f, 0}, {13.9f, .10f, 29.9f}, {.43f, .36f, .25f});
        for (int i = -7; i <= 7; ++i) {
            box(quay, {side * 8.15f, .72f, static_cast<float>(i) * 2.f}, {.31f, .18f, 1.90f},
                i % 2 ? Vec3{.42f, .42f, .36f} : Vec3{.33f, .34f, .30f});
        }

        auto& pierActor = scene.spawn("Timber pier");
        for (int i = -5; i <= 5; ++i) {
            const float z = pier.y + static_cast<float>(i) * .23f;
            box(pierActor, {side * 7.72f, .24f, z}, {1.25f, .16f, .215f},
                i % 2 ? Vec3{.40f, .24f, .12f} : Vec3{.34f, .18f, .085f});
        }
        const Vec3 signal = side < 0 ? Vec3{1.f, .52f, .09f} : Vec3{.22f, .83f, .65f};
        for (float offset : {-1.1f, 1.1f}) {
            box(pierActor, {side * 7.24f, .34f, pier.y + offset}, {.16f, .86f, .16f}, {.27f, .15f, .065f});
            box(pierActor, {side * 7.24f, .84f, pier.y + offset}, {.20f, .18f, .20f}, signal, MaterialShader::Unlit);
        }

        for (int i = -2; i <= 2; ++i) {
            const float z = static_cast<float>(i) * 5.25f + side * .6f;
            const float x = side * (10.7f + .35f * static_cast<float>(i % 2));
            const float wallHeight = 1.9f + .24f * static_cast<float>((i + 2) % 3);
            auto& house = scene.spawn("Warehouse");
            box(house, {x, .71f + wallHeight / 2, z}, {3.25f, wallHeight, 3.75f}, {.63f, .51f, .32f});
            box(house, {x - side * 1.64f, 1.23f, z}, {.065f, 1.03f, .83f}, {.16f, .081f, .04f});
            for (float gableSide : {-1.f, 1.f}) {
                auto& roof = box(house, {x + gableSide * .91f, wallHeight + 1.27f, z}, {2.12f, .13f, 3.98f},
                                 i % 2 ? Vec3{.30f, .088f, .053f} : Vec3{.43f, .135f, .069f});
                roof.transform.rotation.z = -gableSide * .52f;
            }
        }
        for (int i = 0; i < 4; ++i) {
            const float z = pier.y + 1.65f + .62f * static_cast<float>(i);
            auto& crate = box(quay, {side * 8.65f, .96f, z}, {.55f, .50f, .55f}, {.50f, .26f, .10f});
            crate.transform.rotation.y = .12f * static_cast<float>(i);
        }
    }

    void updatePresentation() {
        ship_->transform.position = {voyage_.position.x, 0, voyage_.position.y};
        ship_->transform.rotation.y = voyage_.heading;
        cargo_->setEnabled(voyage_.delivery == Delivery::InTransit);
        if (displayed_ == voyage_.delivery) return;
        displayed_ = voyage_.delivery;
        switch (voyage_.delivery) {
        case Delivery::AwaitingCargo: objective_->setText("1 / 2   Collect cargo at the amber pier."); break;
        case Delivery::InTransit: objective_->setText("2 / 2   Deliver cargo to the green pier."); break;
        case Delivery::Complete: objective_->setText("Cargo delivered. Press R for another run."); break;
        }
    }

    std::shared_ptr<const Mesh> cube_ = Mesh::cube();
    Voyage voyage_;
    Vec2 direction_;
    bool tradeRequested_ = false;
    bool resetRequested_ = false;
    std::optional<Delivery> displayed_;
    Actor* ship_ = nullptr; // The sole active scene owns these for the duration of run().
    MeshComponent* cargo_ = nullptr;
    TextLabel* objective_ = nullptr;
};

int smoke(DesktopHost& host, Harbor& harbor, const std::filesystem::path& capture) {
    auto frame = harbor.callbacks();
    double time = 0;
    const auto check = [](bool value, const char* message) {
        if (!value) throw std::runtime_error(message);
    };
    const auto step = [&] { check(host.step(frame, time += .05), "Window closed during smoke test."); };
    const auto action = [&](InputActionId id, Vec2 value) {
        const InputPacket packet{static_cast<double>(InputEventType::ActionValue), static_cast<double>(id),
                                 1, value.x, value.y};
        check(host.application().submitInput({&packet, 1}), "Smoke input was rejected.");
    };
    const auto tap = [&](InputActionId id) {
        action(id, {1, 0});
        step();
        action(id, {});
        step();
    };
    const auto sail = [&](Vec2 destination) {
        for (int i = 0; i < 240; ++i) {
            const auto position = harbor.voyage().position;
            const Vec2 delta{destination.x - position.x, destination.y - position.y};
            const float remaining = std::hypot(delta.x, delta.y);
            if (remaining < .2f) {
                action(InputActions::Move, {});
                step();
                return;
            }
            action(InputActions::Move, {delta.x / remaining, delta.y / remaining});
            step();
        }
        throw std::runtime_error("Boat could not reach a pier.");
    };

    for (int i = 0; i < 120 && host.diagnostics().presentedFrames < 2; ++i) step();
    const auto diagnostics = host.diagnostics();
    check(diagnostics.ready && diagnostics.backend == DesktopBackend::Direct3D12 &&
          diagnostics.presentedFrames >= 2, "Direct3D 12 did not present the harbor.");
    tap(InputActions::Interact);
    check(harbor.voyage().delivery == Delivery::AwaitingCargo, "Trade succeeded away from a pier.");
    sail(eastPier);
    tap(InputActions::Interact);
    check(harbor.voyage().delivery == Delivery::AwaitingCargo, "Delivery succeeded without cargo.");
    sail(westPier);
    tap(InputActions::Interact);
    check(harbor.voyage().delivery == Delivery::InTransit, "Cargo pickup failed.");
    host.captureFrame(capture);
    for (int i = 0; i < 120 && host.capturePending(); ++i) step();
    check(!host.capturePending() && host.captureError().empty() && std::filesystem::exists(capture),
          "Harbor framebuffer capture failed.");
    sail(eastPier);
    tap(InputActions::Interact);
    check(harbor.voyage().delivery == Delivery::Complete, "Cargo delivery failed.");
    tap(resetRoute);
    check(harbor.voyage().delivery == Delivery::AwaitingCargo && harbor.voyage().position.y == 6,
          "Restart did not restore the starting voyage.");
    host.requestClose();
    check(!host.step(), "Smoke window did not close.");
    std::cout << "Direct3D 12 harbor smoke passed: sailing, pickup, delivery, restart and frame capture.\n";
    return 0;
}
} // namespace

int main(int argc, char** argv) try {
    const bool smokeMode = argc == 3 && std::string_view(argv[1]) == "--smoke";
    if (argc != 1 && !smokeMode) {
        std::cerr << "Usage: Hansa2 [--smoke <capture.ppm>]\n";
        return 2;
    }
    DesktopSettings settings;
    settings.title = "Hansa 2";
    settings.backend = DesktopBackend::Direct3D12;
    settings.hidden = smokeMode;
    DesktopHost host(settings);
    Harbor harbor(host);
    return smokeMode ? smoke(host, harbor, argv[2]) : host.run(harbor.callbacks());
} catch (const std::exception& error) {
    std::cerr << "Hansa 2: " << error.what() << '\n';
    return 1;
}
