// A yard to drive in: made-up ground, and a truck that moves as one does, with an engine that starts, wheels that turn slowly and brakes
#pragma once
#include "../src/road/drive.h"
#include "../src/road/trail.h"
#include <functional>

inline road::Land Flat(int w, int h, const std::function<float(double, double)>& y = [](double, double) { return 0.f; }, const std::function<int(double, double)>& kind = [](double, double) { return (int)road::GROUND; }) {
    road::Land l;
    l.w = w; l.h = h; l.x0 = -w / 2.; l.z0 = -h / 2.;
    for (int i = 0; i < w * h; i++) { l.y.push_back(y(l.X(i), l.Z(i))); l.kind.push_back((uint8_t)kind(l.X(i), l.Z(i))); }
    return l;
}
struct Toy {
    road::Truck truck;
    road::State s;
    double side = 1;                                               // -1: its game takes + for the right
    double lock = 0, start = 1.1, pull = 2.2, lag = .7;
    bool dead = false;
    std::vector<road::Box> walls; std::vector<road::Round> trees; bool hit = false, folded = false, wet = false; double most_back = 0;
    const road::Land* land = nullptr;
    void Step(double dt, const road::Input& in) {
        if (dead) { s.speed = 0; return; }
        if (start > 0) { start -= dt; return; }
        const double to = side * std::clamp((double)in.steer, -1., 1.);
        lock += std::clamp(to - lock, -lag * dt * 2, lag * dt * 2);
        double a = in.gas * pull;
        if (land) { const int i = land->At(s.x, s.z), j = land->At(s.x + std::sin(s.yaw) * 2, s.z + std::cos(s.yaw) * 2); if (i >= 0 && j >= 0) a -= 9.8 * .6 * (land->y[(size_t)j] - land->y[(size_t)i]) / 2; }
        const double drag = .25 + .05 * std::fabs(s.speed) + 4.5 * in.brake;
        double v = s.speed + a * dt;
        v = v > 0 ? std::max(0., v - drag * dt) : std::min(0., v + drag * dt);
        const double yaw = s.yaw + v * dt * lock / truck.turn, x = s.x + std::sin(yaw) * v * dt, z = s.z + std::cos(yaw) * v * dt;
        for (double u = -truck.tail + truck.half; u <= truck.nose - truck.half + .01; u += .5) {
            const double px = x + std::sin(yaw) * u, pz = z + std::cos(yaw) * u;
            for (const auto& b : walls) if (road::Away(b, px, pz) < truck.half) { hit = true; s.speed = 0; return; }
            for (const auto& t : trees) if (std::hypot(px - t.x, pz - t.z) < truck.half + t.r) { hit = true; s.speed = 0; return; }
        }
        if (truck.trail.arm > 0) {                                 // and its trailer, which folds and hits things as well
            const road::Trail& b = truck.trail;
            const double tow = road::Swing(truck, s.tow, { s.x, s.z, s.yaw }, { x, z, yaw });
            const road::Pose a = road::Wheels(truck, x, z, yaw, tow);
            if (std::fabs(road::Turned(yaw - tow)) > 1.25) { folded = true; s.speed = 0; return; }
            for (double u = -b.tail + b.half; u <= b.nose - b.half + .01; u += .5) {
                const double px = a.x + std::sin(tow) * u, pz = a.z + std::cos(tow) * u;
                for (const auto& o : walls) if (road::Away(o, px, pz) < b.half) { hit = true; s.speed = 0; return; }
                for (const auto& t : trees) if (std::hypot(px - t.x, pz - t.z) < b.half + t.r) { hit = true; s.speed = 0; return; }
                if (land) if (const int i = land->At(px, pz); i < 0 || land->kind[(size_t)i] == road::WATER) wet = true;
            }
            s.tow = tow; most_back = std::min(most_back, v);
        }
        s.speed = v; s.yaw = yaw; s.x = x; s.z = z;
    }
};
