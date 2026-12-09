#version 330
uniform sampler2D uTexture;
uniform vec4 uEffects;
in vec2 vUV;
in vec4 vColor;
out vec4 fragColor;
void main() {
    vec4 color = texture(uTexture, vUV) * vColor;
    if (uEffects.x > 0.5) {
        float scanline = 0.90 + 0.10 * cos(vUV.y * min(uEffects.y, 360.0) * 6.2831853);
        vec2 screen = vUV * 2.0 - 1.0;
        float vignette = 1.0 - 0.12 * dot(screen, screen);
        color.rgb *= scanline * vignette;
    }
    fragColor = color;
}
