#include "Scene.h"
#include <cassert>
#include <cmath>

Point difference(Point a, Point b) {
    return {a.x-b.x,a.y-b.y,a.z-b.z};
}

int main() {
    auto cube = makeCube();
    assert(cube.size() == 36);
    for (int i = 0; i < 36; i += 3) {
        auto p = cube[i].position;
        auto a = difference(cube[i+1].position,p);
        auto b = difference(cube[i+2].position,p);
        Point cross{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
        for (int j = i; j < i+3; j++) {
            auto n = cube[j].normal;
            assert(cross.x == 4*n.x && cross.y == 4*n.y && cross.z == 4*n.z);
            assert(p.x*n.x + p.y*n.y + p.z*n.z == 1);
        }
    }
    InputDevice keys;
    Scene s;
    keys.set(Space,true);
    s.update(keys,0);
    keys.set(Space,true);
    s.update(keys,1);
    assert(!s.spin && s.data.yaw == Constants{}.yaw);
    keys.set(Right,true);
    float start = s.data.yaw;
    for (int i = 0; i < 60; ++i) s.update(keys,1.f/60);
    assert(std::abs(s.data.yaw-start-1.6f) < 0.0001f);
    keys.set(Right,false);
    keys.set(Clear,true);
    s.update(keys,0);
    assert(s.clearOnly);
    keys.set(Reset,true);
    s.update(keys,0);
    assert(s.spin && !s.clearOnly && s.data.yaw == start);
}
