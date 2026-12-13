#version 450

layout(push_constant) uniform FramePushConstants {
    float time;
    float aspect;
    float pad0;
    float pad1;
} pc;

layout(location = 0) out mediump vec3 vColor;

// Zero-vertex-buffer procedural triangle vertices in NDC space
const vec2 kPositions[3] = vec2[](
    vec2( 0.0,  -0.55),
    vec2( 0.52,  0.42),
    vec2(-0.52,  0.42)
);

const vec3 kColors[3] = vec3[](
    vec3(1.00, 0.28, 0.16), // Sunset Vermilion
    vec3(0.98, 0.72, 0.18), // Golden Horizon
    vec3(0.14, 0.66, 0.98)  // Coastal Cyan
);

void main() {
    float angle = pc.time * 1.15;
    float c = cos(angle);
    float s = sin(angle);
    float pulse = 0.92 + 0.08 * sin(pc.time * 2.4);

    vec2 p = kPositions[gl_VertexIndex] * pulse;
    vec2 rotated = vec2(
        p.x * c - p.y * s,
        p.x * s + p.y * c
    );

    // Aspect-ratio correction so the triangle stays equilateral on widescreen mobile displays
    if (pc.aspect > 1.0) {
        rotated.x /= pc.aspect;
    } else if (pc.aspect > 0.0) {
        rotated.y *= pc.aspect;
    }

    gl_Position = vec4(rotated, 0.0, 1.0);
    vColor = kColors[gl_VertexIndex];
}
