#version 330
layout(location=0) out vec4 FragColor;
in vec2 v_Uv;
in vec4 v_Tint;
uniform sampler2D u_Glyph;
void main() {
    float coverage=texture(u_Glyph,v_Uv).r;
    FragColor=vec4(v_Tint.rgb,v_Tint.a*coverage);
}
