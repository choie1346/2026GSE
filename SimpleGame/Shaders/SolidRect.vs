#version 330

layout(location=0) in vec3 a_Position;
layout(location=1) in float a_Coverage;
layout(location=2) in vec4 a_Tint;
layout(location=3) in vec2 a_Uv;
layout(location=4) in vec4 a_InstanceBasis;
layout(location=5) in vec4 a_InstanceOffset;
out vec2 v_Uv;
out vec2 v_Local;
uniform bool u_Instanced;
uniform bool u_Model;
uniform vec2 u_ModelScale;
out vec4 v_Tint;
out float v_Coverage;
uniform vec4 u_Trans;

void main()
{
	vec4 newPosition;
	newPosition.xy = a_Position.xy*u_Trans.w + u_Trans.xy;
    if(u_Model) newPosition.xy=a_Position.xy*u_ModelScale+u_Trans.xy;
    v_Tint=u_Model?a_Tint:vec4(1.0);
    v_Uv=a_Uv;
    v_Local=a_Position.xy;
    if(u_Instanced) {
        vec2 p=vec2(dot(a_InstanceBasis.xy,a_Position.xy),dot(a_InstanceBasis.zw,a_Position.xy))+a_InstanceOffset.xy;
        newPosition.xy=p*u_ModelScale;
        v_Tint.rgb*=1.0+a_InstanceOffset.z;
    }
	newPosition.z = 0;
	newPosition.w= 1;
	gl_Position = newPosition;
    v_Coverage=a_Coverage;
}
