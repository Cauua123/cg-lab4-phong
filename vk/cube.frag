#version 450
layout(location=0) in vec3 world;
layout(location=1) in vec3 faceNormal;
layout(location=0) out vec4 result;

void main() {
    vec3 N = normalize(faceNormal);
    vec3 L = normalize(vec3(2,3,-4) - world);
    vec3 V = normalize(vec3(0,0,-5) - world);
    float diffuse = max(dot(N,L),0.0);
    float specular = 0.0;
    if (diffuse > 0.0)
        specular = pow(max(dot(reflect(-L,N),V),0.0),32.0);
    vec3 color = vec3(0.13,0.68,0.96);
    result = vec4(color * (0.22 + 0.78 * diffuse) + 0.7 * specular, 1.0);
}
