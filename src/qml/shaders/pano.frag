#version 440
// Looks around inside a 360 degree photo (equirectangular).
// Build: scripts/build-shaders.sh
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float yaw;    // radians right of the middle of the photo
    float pitch;  // radians up
    float tanX;   // tangent of half the view's width and height
    float tanY;
};
layout(binding = 1) uniform sampler2D source;

const float PI = 3.14159265358979;

void main() {
    vec3 d = normalize(vec3((qt_TexCoord0.x * 2.0 - 1.0) * tanX, (1.0 - qt_TexCoord0.y * 2.0) * tanY, 1.0));
    float cp = cos(pitch), sp = sin(pitch);
    d = vec3(d.x, d.y * cp + d.z * sp, d.z * cp - d.y * sp);
    float u = fract(0.5 + (atan(d.x, d.z) + yaw) / (2.0 * PI));
    float v = acos(clamp(d.y, -1.0, 1.0)) / PI;
    fragColor = vec4(textureLod(source, vec2(u, v), 0.0).rgb, 1.0) * qt_Opacity;
}
