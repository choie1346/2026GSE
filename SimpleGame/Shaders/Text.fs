#version 330
layout(location=0) out vec4 FragColor;
in vec2 v_Uv;
in vec4 v_Tint;
uniform sampler2D u_Glyph;
uniform bool u_ColorImage;
void main() {
    vec4 sampleColor=texture(u_Glyph,v_Uv);
    FragColor=u_ColorImage ? sampleColor*v_Tint : vec4(v_Tint.rgb,v_Tint.a*sampleColor.r);
}
