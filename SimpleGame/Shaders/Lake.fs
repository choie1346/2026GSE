#version 330
layout(location=0) out vec4 FragColor;
uniform vec4 u_Color;
in vec4 v_Tint;
uniform vec2 u_Origin;
uniform float u_Time;
uniform float u_RenderScale;
uniform bool u_GenericWater;
uniform vec4 u_Lake;

float waves(vec2 p){
    return sin(p.x*.8+p.y*.55+u_Time*.65)*.42+sin(p.y*1.1-p.x*.40-u_Time*.48)*.22;
}
void main(){
    vec2 p=gl_FragCoord.xy/max(u_RenderScale,1.)+u_Origin;
    vec2 world=vec2(p.x/84.-p.y/42.,-p.x/84.-p.y/42.);
    float shore=1.-length((world-u_Lake.xy)/u_Lake.zw);
    if(u_GenericWater)shore=.32;
    float depth=smoothstep(0.,.55,shore);
    float height=waves(world);
    vec2 slope=vec2(waves(world+vec2(.05,0))-height,waves(world+vec2(0,.05))-height)/.05;
    vec3 normal=normalize(vec3(-slope*.11,1.));
    vec3 light=normalize(vec3(-.45,.6,1.)),view=normalize(vec3(0,-.7,1.));
    float specular=pow(max(dot(normal,normalize(light+view)),0.),32.);
    vec3 water=mix(vec3(.42,.77,.83),vec3(.22,.61,.76),depth);
    float ribbon=pow(max(0.,sin(world.x*1.2+world.y*.75+height+u_Time*.4)),10.);
    float reflection=pow(max(0.,sin(world.x*.45-world.y*.8-height+u_Time*.25)),8.);
    water+=vec3(.17,.20,.21)*ribbon*.70+vec3(.12,.15,.17)*reflection*.40+vec3(.16,.18,.18)*specular;
    float rim=1.-smoothstep(.015,.085,shore);
    if(u_GenericWater)rim=0.;
    water=mix(water,vec3(.48,.80,.84),rim*.8);
    FragColor=vec4(water,u_Color.a*v_Tint.a);
}
