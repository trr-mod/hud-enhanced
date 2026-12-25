#include "scene.h"

#include <mutex>

#include "games.h"

namespace scene {

namespace {

struct Camera {
    double to[3][3], at[3], half = 0;             // the rotation, by rows: right, down, ahead; where it is; the tangent of half the height
} g_camera;
std::mutex g_lock;

}  // namespace

void take() {
    const tomb::World& w = tomb::now->world;
    const int32_t(&view)[3][4] = tomb::at<const int32_t[3][4]>(w.view);
    // As the game does it for this picture: between the last two ticks.
    const double before = tomb::at<const float>(w.fov_before), part = tomb::at<const int32_t>(w.frame_frac) / 256.0;
    Camera c;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) c.to[i][j] = view[i][j] / 16384.0;
        c.at[i] = view[i][3];
    }
    c.half = before + (tomb::at<const float>(w.fov) - before) * part;
    const std::lock_guard hold(g_lock);
    g_camera = c;
}

bool project(const Place& p, int w, int h, double& x, double& y) {
    Camera c;
    {
        const std::lock_guard hold(g_lock);
        c = g_camera;
    }
    const double from[3] = {p.x - c.at[0], p.y - c.at[1], p.z - c.at[2]};
    double v[3];
    for (int i = 0; i < 3; ++i) v[i] = c.to[i][0] * from[0] + c.to[i][1] * from[1] + c.to[i][2] * from[2];
    if (v[2] < 64 || !(c.half > 0.01)) return false;
    const double scale = h / 2.0 / c.half / v[2];
    x = w / 2.0 + v[0] * scale;
    y = h / 2.0 + v[1] * scale;
    return true;
}

}  // namespace scene
