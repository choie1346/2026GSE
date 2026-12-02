#version 330 core
layout(location=0) in vec3 a_Position;
layout(location=1) in vec3 a_Normal;
layout(location=2) in vec4 a_Color;
layout(location=3) in vec4 a_Surface;
uniform vec3 u_Pose;
uniform vec4 u_Screen;
uniform float u_Size;
uniform int u_ShadowPass;
uniform bool u_Painted,u_Studio;
uniform bool u_Building;
uniform float u_FloorOffset;
uniform vec2 u_JointHeight;
out vec3 v_Position;out vec3 v_Normal;out vec3 v_Color;out vec3 v_Surface;out vec3 v_Shadow;
out vec2 v_ProfileUV;
vec3 turn(vec3 p,float a){return vec3(cos(a)*p.x-sin(a)*p.y,sin(a)*p.x+cos(a)*p.y,p.z);}
vec3 swing(vec3 p,float a){return vec3(p.x,cos(a)*p.y-sin(a)*p.z,sin(a)*p.y+cos(a)*p.z);}
void main(){vec3 p=a_Position,n=a_Normal;int joint=int((u_Painted?a_Surface.x:a_Surface.w)+.5);
 if(joint>0){bool leg=joint>2;float side=(joint==1||joint==3)?-1.:1.;
  float amplitude=u_Painted?(leg?.23:-.16):(leg?.30:-.22);
  float angle=sin(u_Pose.y)*u_Pose.z*side*amplitude;
  vec3 pivot=vec3(0.,0.,leg?u_JointHeight.y:u_JointHeight.x);p=swing(p-pivot,angle)+pivot;n=swing(n,angle);}
 p.z+=abs(sin(u_Pose.y))*u_Pose.z*.028+u_FloorOffset;p=turn(p,u_Pose.x);n=turn(n,u_Pose.x);
 vec3 L=normalize(vec3(-.45,-.65,.85)),U=normalize(vec3(.65,-.45,0.)),V=cross(L,U),q=p-vec3(0,0,u_Building?1.80:1.15);
 float extent=u_Building?4.8:1.8;
 vec3 light=vec3(dot(q,U)/extent,dot(q,V)/extent,-dot(q,L)/(u_Building?7.:3.2));v_Shadow=light*.5+.5;
 v_Position=p;v_Normal=n;v_Color=a_Color.xyz;v_ProfileUV=a_Color.zw;v_Surface=a_Surface.xyz;
 if(u_ShadowPass==1)gl_Position=vec4(light,1);else{
  vec2 tilt=u_Studio?vec2(1.,0.):u_Building?vec2(.8660254,.5):vec2(.91,.414);
  vec2 projected=vec2(p.x,dot(tilt,p.zy))*u_Size+u_Screen.xy;
  gl_Position=vec4(projected*u_Screen.zw,dot(tilt,p.yz*vec2(1.,-1.))*.15,1);}
}
