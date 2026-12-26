#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(binding=0) uniform Scene {
    float pitch, yaw, aspect, padding;
};
layout(location=0) out vec3 world;
layout(location=1) out vec3 faceNormal;

vec3 rotatePoint(vec3 p) {
    float x = p.x*cos(yaw) + p.z*sin(yaw);
    float z = p.z*cos(yaw) - p.x*sin(yaw);
    return vec3(x, p.y*cos(pitch)-z*sin(pitch), p.y*sin(pitch)+z*cos(pitch));
}

void main() {
    world = rotatePoint(position);
    faceNormal = rotatePoint(normal);
    float d = world.z + 5.0;
    // У Vulkan положительное направление Y во viewport идёт вниз.
    gl_Position = vec4(world.x * 2.4 / aspect, -world.y * 2.4, d-1.0, d);
}
