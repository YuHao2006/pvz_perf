#version 450
#ifdef PVZ_RECTANGLE_VIEWPORTS
#extension GL_ARB_shader_viewport_layer_array : require
#endif
layout(constant_id=1) const bool screenAligned = false;
layout(push_constant) uniform Push { vec2 extent; } screen;
layout(location=0) out vec4 color;
layout(location=1) out vec2 uv;
layout(location=2) flat out uint slot;
layout(location=3) flat out uint samplerIndex;

layout(location=0) in uvec4 positionData;
layout(location=1) in uvec4 scaleAndMaterial;
layout(location=2) in uvec4 parentAxes;
layout(location=3) in uvec4 coordinates;

// Match the animation shader approximation after reducing to [-pi, pi].
float sine(float x) {
    precise float x2 = x * x;
    precise float value = x * (0.999999707 + x2 * (-0.166665772 + x2 *
        (0.008332558 + x2 * (-0.000198125755 + x2 * (2.70405121e-06 + x2 * -2.05342445e-08)))));
    return value;
}
vec2 sinCos(float angle) {
    precise float t = angle * 0.15915494 + 0.5;
    precise float x = (t - floor(t) - 0.5) * 6.2831853;
    return vec2(sine(x), sine(1.57079633 - abs(x)));
}

void main() {
    vec4 pose = uintBitsToFloat(positionData);
    uvec2 material = scaleAndMaterial.zw;
    uint textureFlags = material.y;
#ifdef PVZ_RECTANGLE_VIEWPORTS
    gl_ViewportIndex = int((textureFlags >> 12u) & 15u);
#endif
    // Preserve the original strip diagonal for clipped sprites.
    uint corner = uint(gl_VertexIndex) & 3u;
    uint mask = 0u - ((textureFlags >> 24u) & 1u);
    uint alternate = ((corner & 1u) << 1u) + 1u - (corner >> 1u);
    corner = (corner & ~mask) | (alternate & mask);
    uvec2 side = uvec2(corner >> 1u, corner & 1u);
    vec2 scale = uintBitsToFloat(scaleAndMaterial.xy);
    precise vec2 local = vec2(side);
    vec4 parent = uintBitsToFloat(parentAxes);
    if (!screenAligned && (textureFlags & 0x00080000u) != 0u) {
        // Flip V so both triangles share the original top-left/bottom-right diagonal.
        vec2 cornerXY = vec2(side.x, 1u - side.y);
        vec2 grid = pose.zw + cornerXY;
        float x = grid.x, y = grid.y;
        vec4 phase = uintBitsToFloat(coordinates);
        vec2 p = mix(phase.xy, phase.zw, bvec2(cornerXY));
        vec2 wave = vec2(0.0);
        bool edge = x == 0.0 || x == 15.0 || y == 0.0;
        if (!edge && y != 5.0) {
            wave.x = sin(p.y + parent.x * 1.5) * 0.004 + sin(p.y + parent.y * 1.5) * 0.005;
            wave.y = sin(p.x * 4.0 + parent.w * 2.5) * 0.005 +
                sin(p.x * 2.0 + parent.z * 2.5) * 0.04 + sin(p.x * 3.0 + parent.x * 2.5) * 0.02;
        }
        vec2 base = grid / vec2(15.0, 5.0);
        vec2 position = vec2((704.0 / 15.0) * x + 45.0, 30.0 * y + 288.0) + pose.xy;
        float alpha = edge ? 32.0 : material.x != 0u ? 48.0 : x <= 7.0 ? 192.0 : 128.0;
        gl_Position = vec4(position / screen.extent * 2.0 - 1.0, 0, 1);
        uv = (base + wave) + base;
        color = vec4(1.0, 1.0, 1.0, alpha / 255.0);
        slot = textureFlags & 0xfe000fffu;
        samplerIndex = 3u;
        return;
    }
    precise vec2 pos;
    if (!screenAligned && (textureFlags & 0x00200000u) != 0u) {
        precise vec2 cs = sinCos(-pose.z * 0.017453292);
        precise vec2 delta = local * scale + parent.xy;
        pos = vec2(cs.y, -cs.x) * delta.x + cs * delta.y + pose.xy;
    } else {
        precise vec2 xx = sinCos(-pose.z * 0.017453292);
        precise vec2 yy = sinCos(-pose.w * 0.017453292);
        precise vec2 axisX = vec2(xx.y, -xx.x) * scale.x;
        precise vec2 axisY = vec2(yy.x, yy.y) * scale.y;
        precise vec2 point = screenAligned ? local : axisX * local.x + axisY * local.y;
        pos = parent.xz * point.x + parent.yw * point.y + pose.xy;
    }
    gl_Position = vec4(pos / screen.extent * 2.0 - 1.0, 0, 1);
    vec4 bounds = uintBitsToFloat(coordinates);
    uv = mix(bounds.xy, bounds.zw, bvec2(side));
    color = unpackUnorm4x8(material.x).bgra;
    slot = textureFlags & 0xfe000fffu;
    samplerIndex = 1u;
}
