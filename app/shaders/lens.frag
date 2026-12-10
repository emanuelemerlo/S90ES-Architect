// Lente d'ingrandimento del pannello: disco che mostra la zona attorno a "center",
// con un anello sottile e il bordo sfumato. Fuori dal disco è trasparente.
// Compilato in resources/shaders/lens.frag.qsb con tools/build_shaders.sh (qsb di Qt Shader Tools).
#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 center;  // punto da ingrandire, in coordinate della texture (0-1)
    vec2 span;    // mezza larghezza e mezza altezza della zona mostrata, in coordinate della texture
    vec4 ring;    // colore dell'anello
};
layout(binding = 1) uniform sampler2D source;

void main() {
    vec2 d = qt_TexCoord0 - vec2(0.5);
    float r = length(d);
    float inside = 1.0 - smoothstep(0.492, 0.5, r);
    vec4 c = texture(source, center + d * 2.0 * span);
    c = vec4(mix(vec3(0.07, 0.075, 0.085), c.rgb, c.a), 1.0);  // fuori dal pannello: fondo scuro
    float band = smoothstep(0.474, 0.48, r);
    c = mix(c, ring, band);
    fragColor = c * inside * qt_Opacity;
}
