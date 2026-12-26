#pragma once
#include <chrono>
#include <vector>

constexpr int Width = 960, Height = 640;

class Timer {
    using Clock = std::chrono::steady_clock;
    Clock::time_point last = Clock::now();
public:
    float tick() {
        auto now = Clock::now();
        float seconds = std::chrono::duration<float>(now - last).count();
        last = now;
        return seconds;
    }
};

enum Key { Left, Right, Up, Down, Space, Clear, Reset, KeyEsc, KeyCount };

class InputDevice {
    bool held[KeyCount]{};
    bool pressed[KeyCount]{};
public:
    void set(Key k, bool down) {
        if (down && !held[k]) pressed[k] = true;
        held[k] = down;
    }
    bool down(Key k) const { return held[k]; }
    bool take(Key k) {
        bool result = pressed[k];
        pressed[k] = false;
        return result;
    }
};

struct Constants {
    float pitch = 0.42f, yaw = -0.62f;
    float aspect = float(Width) / Height, padding = 0;
};

struct Scene {
    Constants data;
    bool spin = true, clearOnly = false;

    void update(InputDevice& keys, float dt) {
        if (keys.take(Space)) spin = !spin;
        if (keys.take(Clear)) clearOnly = !clearOnly;
        if (spin) data.yaw += 0.55f * dt;
        data.yaw += (keys.down(Right) - keys.down(Left)) * 1.6f * dt;
        data.pitch += (keys.down(Up) - keys.down(Down)) * 1.6f * dt;
        if (keys.take(Reset)) *this = Scene{};
    }
};

struct Point { float x, y, z; };
struct Vertex { Point position, normal; };

// Порядок вершин задаёт лицевую сторону. Нормаль общая для всей грани.
inline std::vector<Vertex> makeCube() {
    Point p[] = {
        {-1,-1,-1}, {-1,1,-1}, {1,1,-1}, {1,-1,-1},
        {-1,-1, 1}, {-1,1, 1}, {1,1, 1}, {1,-1, 1}
    };
    int faces[][4] = {
        {0,1,2,3}, {7,6,5,4}, {4,5,1,0},
        {3,2,6,7}, {1,5,6,2}, {4,0,3,7}
    };
    Point normals[] = {
        {0,0,-1}, {0,0,1}, {-1,0,0},
        {1,0,0}, {0,1,0}, {0,-1,0}
    };
    std::vector<Vertex> vertices;
    for (int i = 0; i < 6; ++i)
        for (int corner : {0,1,2,0,2,3})
            vertices.push_back({p[faces[i][corner]], normals[i]});
    return vertices;
}
