cbuffer Scene : register(b0) {
    float pitch, yaw, aspect, padding;
};

struct Output {
    float4 clip : SV_Position;
    float3 world : TEXCOORD0;
    float3 normal : NORMAL;
};

// Сначала поворот вокруг Y, затем вокруг X.
float3 rotatePoint(float3 p) {
    float x = p.x*cos(yaw) + p.z*sin(yaw);
    float z = p.z*cos(yaw) - p.x*sin(yaw);
    return float3(x, p.y*cos(pitch)-z*sin(pitch), p.y*sin(pitch)+z*cos(pitch));
}

Output VS(float3 position : POSITION, float3 normal : NORMAL) {
    Output o;
    o.world = rotatePoint(position);
    o.normal = rotatePoint(normal);
    // Камера (0,0,-5), перспективное деление на расстояние по Z.
    float d = o.world.z + 5;
    o.clip = float4(o.world.x * 2.4 / aspect, o.world.y * 2.4, d-1, d);
    return o;
}

float4 PS(Output i) : SV_Target {
    float3 N = normalize(i.normal);
    float3 L = normalize(float3(2, 3, -4) - i.world);
    float3 V = normalize(float3(0, 0, -5) - i.world);
    float diffuse = max(dot(N,L),0);
    float specular = 0;
    if (diffuse > 0)
        specular = pow(max(dot(reflect(-L,N),V),0),32);
    float3 color = float3(0.13,0.68,0.96);
    return float4(color * (0.22 + 0.78 * diffuse) + 0.7 * specular, 1);
}
