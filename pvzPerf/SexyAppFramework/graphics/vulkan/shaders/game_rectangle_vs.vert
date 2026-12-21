#version 450
layout(push_constant) uniform Push { vec2 extent; } screen;
layout(location=0) out vec4 color;
layout(location=1) out vec2 uv;
layout(location=2) flat out uint slot;
layout(location=3) flat out uint samplerIndex;

layout(location=0) in uvec4 firstPose;
layout(location=1) in uvec4 scaleAndPosition;
layout(location=2) in uvec4 secondPose;
layout(location=3) in uvec4 parentX;
layout(location=4) in uvec4 parentY;
layout(location=5) in uvec4 material;
layout(location=6) in uvec4 coordinates;
layout(location=7) in uvec4 sizeAndOrigin;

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
    float t = uintBitsToFloat(material.w);
    vec4 a = uintBitsToFloat(firstPose);
    vec4 middle = uintBitsToFloat(scaleAndPosition);
    vec4 last = uintBitsToFloat(secondPose);
    precise vec4 pose = a + t * (vec4(middle.zw, last.xy) - a);
    precise vec2 scale = middle.xy + t * (last.zw - middle.xy);
    precise vec2 xx = sinCos(-pose.z * 0.017453292);
    precise vec2 yy = sinCos(-pose.w * 0.017453292);
    precise vec2 axisX = vec2(xx.y, -xx.x) * scale.x;
    precise vec2 axisY = vec2(yy.x, yy.y) * scale.y;

    // Preserve the original strip diagonal for clipped sprites.
    uint corner = uint(gl_VertexIndex) & 3u;
    uint mask = 0u - ((material.y >> 14u) & 1u);
    uint alternate = ((corner & 1u) << 1u) + 1u - (corner >> 1u);
    corner = (corner & ~mask) | (alternate & mask);
    uvec2 side = uvec2(corner >> 1u, corner & 1u);
    precise vec2 local = uintBitsToFloat(sizeAndOrigin.zw) + vec2(sizeAndOrigin.xy * side);
    precise vec2 point = axisX * local.x + axisY * local.y + pose.xy;
    vec4 mx = uintBitsToFloat(parentX);
    vec4 my = uintBitsToFloat(parentY);
    precise vec2 pos = vec2(mx.x,my.x) * point.x + vec2(mx.y,my.y) * point.y
                      + vec2(mx.z,my.z) + vec2(mx.w,my.w);
    gl_Position = vec4(pos / screen.extent * 2.0 - 1.0, 0, 1);
    vec4 bounds = uintBitsToFloat(coordinates);
    uv = mix(bounds.xy, bounds.zw, bvec2(side));
    color = unpackUnorm4x8(material.x).bgra;
    slot = material.y & ~0x7000u;
    samplerIndex = (material.y >> 12u) & 3u;
}
