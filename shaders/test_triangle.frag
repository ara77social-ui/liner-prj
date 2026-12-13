#version 450

layout(push_constant) uniform FramePushConstants {
    float time;
    float aspect;
    float pad0;
    float pad1;
} pc;

layout(location = 0) in mediump vec3 vColor;
layout(location = 0) out mediump vec4 outColor;

void main() {
    // Use mediump (FP16) arithmetic for mobile ALU throughput and power efficiency
    mediump float shimmer = 0.90 + 0.10 * sin(mediump float(pc.time) * 3.0);
    mediump vec3 color = vColor * shimmer;
    outColor = vec4(color, 1.0);
}
