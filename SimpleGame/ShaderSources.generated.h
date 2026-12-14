// Generated from Shaders by GenerateShaderSources.ps1. Do not edit directly.
#pragma once
namespace ShaderSources {
struct Entry { const char* path; const char* source; };
static const Entry entries[] = {
{"./Shaders/SolidRect.vs", R"GLSL(#version 330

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
)GLSL"},
{"./Shaders/SolidRect.fs", R"GLSL(#version 330

layout(location=0) out vec4 FragColor;
in float v_Coverage;
in vec4 v_Tint;
in vec2 v_Local;
uniform vec4 u_Flame;

uniform vec4 u_Color;
uniform int u_Material;
uniform vec2 u_Origin;
uniform float u_Time;
uniform float u_RenderScale;
uniform vec4 u_Shadow;

float hash(vec2 p) { return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }
float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1)),f.x),f.y);
}
float surface(vec2 p){return noise(p*.055)*.65+noise(p*.17)*.25+noise(p*.48)*.1;}

void main()
{
	vec2 p=gl_FragCoord.xy/max(u_RenderScale,1.0)+u_Origin;
	vec3 color=u_Color.rgb*v_Tint.rgb;
    if(u_Material==7) {
        vec2 uv=(gl_FragCoord.xy-u_Flame.xy)/u_Flame.zw;
        float n=noise(vec2(uv.x*4.0,uv.y*5.0-u_Time*3.8));
        float sway=sin(uv.y*5.0-u_Time*4.0)*.10*uv.y;
        float edge=(1.0-uv.y)*.65-abs(uv.x+sway)+(n-.5)*.23;
        float coverage=smoothstep(-.06,.07,edge)*smoothstep(0.0,.08,uv.y);
        vec3 fire=mix(vec3(1.0,.20,.045),vec3(1.0,.90,.42),clamp(edge*2.5,0.0,1.0));
        FragColor=vec4(fire,coverage*(1.0-smoothstep(.85,1.0,uv.y)));
        return;
    }
    if(u_Material==6) {
        vec2 offset=gl_FragCoord.xy-u_Shadow.xy;
        vec2 direction=normalize(vec2(.88,-.47));
        float along=dot(offset,direction), across=dot(offset,vec2(-direction.y,direction.x));
        float reach=u_Shadow.w;
        float radius=u_Shadow.z;
        float t=clamp(along/max(reach,1.0),0.0,1.0);
        vec2 q=vec2((along-reach*.45)/(radius+reach*.6),across/(radius*.36+reach*.08));
        float penumbra=mix(.16,.48,t);
        float shadowCoverage=1.0-smoothstep(1.0-penumbra,1.0+penumbra,length(q));
        float contact=exp(-dot(offset/vec2(radius*.7,radius*.25),offset/vec2(radius*.7,radius*.25))*2.0);
        FragColor=vec4(u_Color.rgb,u_Color.a*max(shadowCoverage*.72,contact));
        return;
    }
    if(u_Material==2||u_Material==5||u_Material==12){
        vec2 world=vec2(p.x/84.-p.y/42.,-p.x/84.-p.y/42.);
        float broad=noise(world*.19);
        if(u_Material==2){
            color=vec3(.44,.64,.27)*(.96+.07*broad);
            vec2 cell=floor(world/1.45),q=fract(world/1.45)-vec2(.3+.4*hash(cell),.3+.4*hash(cell+9.));
            float blades=0.;
            for(int i=-1;i<=1;++i){
                float x=q.x+float(i)*.038-q.y*float(i)*.30;
                blades=max(blades,(1.-smoothstep(.009,.025,abs(x)))*smoothstep(-.035,.025,q.y)*(1.-smoothstep(.09,.17,q.y)));
            }
            color=mix(color,vec3(.24,.43,.12),blades*step(.78,hash(cell+3.))*.65);
        }else if(u_Material==5){
            color=vec3(.65,.45,.25)*(.96+.07*broad);
            vec2 q=fract(world*.8)-.5;
            float pebble=(1.-smoothstep(.015,.05,length(q)))*step(.87,hash(floor(world*.8)));
            color=mix(color,vec3(.49,.34,.22),pebble*.40);
        }else{
            vec2 point=world*1.8,cell=floor(point),q=fract(point),closest=vec2(0);
            float nearest=8.,stoneID=0.;
            for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
                vec2 offset=vec2(x,y),centre=.24+.52*vec2(hash(cell+offset),hash(cell+offset+31.));
                vec2 delta=q-offset-centre;float d=length(delta);
                if(d<nearest){nearest=d;closest=delta;stoneID=hash(cell+offset+17.);}
            }
            float radius=.39;
            vec3 stone=mix(vec3(.47,.51,.53),vec3(.59,.54,.45),stoneID);
            vec3 normal=normalize(vec3(closest*1.8,sqrt(max(.01,1.-nearest*nearest/(radius*radius)))));
            float lighting=.80+.24*max(dot(normal,normalize(vec3(-.4,.5,1))),0.);
            color=mix(vec3(.36,.37,.28),stone*lighting,1.-smoothstep(radius-.035,radius,nearest));
        }
    }else if(u_Material==13){
        // Biome ground retains its authored colour instead of the generic grass palette.
        vec2 world=vec2(p.x/84.-p.y/42.,-p.x/84.-p.y/42.);
        color*=.92+.12*noise(world*.8)+.035*noise(world*6.);
    }else if(u_Material==1) {
        vec2 grid=vec2(p.x+floor(p.y/12.0)*13.0,p.y)/vec2(27,12);
        vec2 f=fract(grid);
        float mortar=smoothstep(0.02,0.10,min(f.x,f.y));
        color*=mix(0.70,1.05,mortar)*(0.92+noise(p*.18)*.16);
    } else if(u_Material==2) {
        float patches=noise(p*.025);
        color=mix(vec3(.33,.43,.25),color,smoothstep(.20,.64,patches));
        color*=.94+noise(p*.18)*.10;
        vec2 blades=vec2(p.x*.8,p.y*.13+sin(p.x*.15+u_Time*.8)*.22);
        float blade=pow(noise(blades),6.0);
        color+=vec3(.09,.13,.045)*blade;
    } else if(u_Material==5) {
        float grain=noise(p*.55);
        color*=.82+noise(p*.05)*.22+grain*.16;
        float stone=smoothstep(.76,.87,noise(p*.23));
        color=mix(color,vec3(.51,.49,.40),stone*.55);
        // Fine relief catches the same upper-left light as the projected shadows.
        float h=surface(p);
        vec3 n=normalize(vec3((h-surface(p+vec2(1,0)))*2.8,(h-surface(p+vec2(0,1)))*2.8,1));
        color*=.72+.35*max(dot(n,normalize(vec3(-.5,.7,1))),0.0);
    } else if(u_Material==3) {
        float wave=sin(p.y*.13+sin(p.x*.025+u_Time)*2.0-u_Time*1.7);
        float ripple=sin(p.x*.035+p.y*.09+u_Time*.9);
        color+=vec3(.12,.19,.18)*pow(max(0.0,wave*ripple),8.0);
        color*=.9+noise(p*.013+vec2(u_Time*.02,0))*.25;
    } else if(u_Material==4) {
        vec2 f=fract(vec2(p.x+floor(p.y/8.0)*5.0,p.y)/vec2(12,8));
        color*=.75+.25*smoothstep(.02,.16,min(f.x,f.y));
        color+=noise(p*.3)*.04;
    }
    if(u_Material!=0) {
        float clouds=noise(p*.002+vec2(u_Time*.009,0));
        color*=.92+.11*clouds;
        color*=vec3(1.035,1.01,.965);
    }
	FragColor = vec4(color,u_Color.a*v_Tint.a*v_Coverage);
}
)GLSL"},
{"./Shaders/Lake.fs", R"GLSL(#version 330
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
)GLSL"},
{"./Shaders/PostProcess.vs", R"GLSL(#version 330

layout(location=0) in vec3 a_Position;
out vec2 v_Uv;

void main()
{
	v_Uv = a_Position.xy * 0.5 + 0.5;
	gl_Position = vec4(a_Position, 1.0);
}
)GLSL"},
{"./Shaders/PostProcess.fs", R"GLSL(#version 330

in vec2 v_Uv;
layout(location=0) out vec4 FragColor;

uniform sampler2D u_Scene;
uniform float u_Time;
uniform bool u_Enabled;
uniform vec2 u_Resolution;
uniform bool u_Atmosphere;
uniform vec2 u_Camera;
uniform vec2 u_Viewport;
uniform int u_Ending;

float hash(vec2 p){p=fract(p*vec2(.1031,.11369));p+=dot(p,p.yx+19.19);return fract(p.x*p.y);}
float mist(vec2 p){
    vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);
}

void main()
{
	if(!u_Enabled){FragColor=texture(u_Scene,v_Uv);return;}
	vec2 pixel=1.0/u_Resolution;
    vec3 center=texture(u_Scene,v_Uv).rgb;
    vec3 north=texture(u_Scene,v_Uv+vec2(0,pixel.y)).rgb;
    vec3 south=texture(u_Scene,v_Uv-vec2(0,pixel.y)).rgb;
    vec3 east=texture(u_Scene,v_Uv+vec2(pixel.x,0)).rgb;
    vec3 west=texture(u_Scene,v_Uv-vec2(pixel.x,0)).rgb;
    vec3 weights=vec3(.299,.587,.114);
    float contrast=max(max(dot(north,weights),dot(south,weights)),max(dot(east,weights),dot(west,weights)))
        -min(min(dot(north,weights),dot(south,weights)),min(dot(east,weights),dot(west,weights)));
    vec3 color=mix(center,(north+south+east+west+center*4.0)/8.0,smoothstep(.07,.25,contrast)*.65);
    vec3 bloom=vec3(0);
    const vec2 taps[4]=vec2[4](vec2(1,1),vec2(-1,1),vec2(1,-1),vec2(-1,-1));
    for(int i=0;i<4;++i) {
        vec3 sampleColor=texture(u_Scene,v_Uv+taps[i]*pixel*6.0).rgb;
        bloom+=max(sampleColor-vec3(.68),vec3(0));
    }
    color+=bloom*.085;
	float edge = distance(v_Uv, vec2(0.5, 0.52));
	float vignette = 1.0 - smoothstep(0.34, 0.82, edge) * 0.08;
	float warmLight = 0.003 * sin(u_Time * 0.32);

	color = pow(max(color, vec3(0.0)), vec3(0.87));
	color += vec3(warmLight, warmLight * 0.72, warmLight * 0.30);
	color *= vignette;
    color=mix(color,vec3(.75,.88,.86),.035);
	color = mix(color, color * vec3(1.04, 1.01, 0.97), 0.24);

    if(u_Atmosphere){
        // A single compositing pass: world-anchored, slowly drifting mist.
        // The painter-ordered 2.5D world has no scene depth texture.
        vec2 world=(v_Uv-.5)*u_Viewport+u_Camera;
        float playerX=u_Camera.x/84.-u_Camera.y/42.;
        float town=1.-smoothstep(-6.,10.,playerX);
        float dusk=mix(.58,.86,town);
        float luminance=dot(color,weights);
        color=mix(color,vec3(luminance),.10*town);
        color*=mix(vec3(.85,.92,.99),vec3(.80,.85,1.02),town);
        color+=vec3(.025,.018,.065)*(1.-luminance)*dusk;
        float drift=u_Time*.018;
        float cloud=mist(world*vec2(.0019,.0038)+vec2(drift,-drift*.28));
        float detail=mist(world*vec2(.0042,.007)+vec2(-drift*.7,drift*.22));
        float ribbon=smoothstep(.36,.72,cloud*.72+detail*.28);
        float wisps=smoothstep(.43,.80,mist(world*vec2(.0018,.012)+vec2(drift*.6,-drift*.30)));
        float farMist=smoothstep(.28,.98,v_Uv.y);
        float edgeMist=smoothstep(.26,.72,length((v_Uv-vec2(.5,.46))*vec2(1.,.8)));
        float playerClear=1.-.70*exp(-dot((v_Uv-vec2(.5,.48))*vec2(4.,4.8),(v_Uv-vec2(.5,.48))*vec2(4.,4.8)));
        float fog=(.035+farMist*.19+ribbon*.20+wisps*.19+edgeMist*.10)*playerClear*dusk;
        vec3 fogColor=mix(vec3(.40,.66,.73),vec3(.63,.61,.86),farMist*.65+ribbon*.20);
        color=mix(color,fogColor,clamp(fog,0.,.47));
        // Broad moonbeams are inexpensive analytic bands, softened by the mist.
        float beam=pow(.5+.5*sin(world.x*.0028+world.y*.0016+1.3),12.);
        color+=vec3(.12,.19,.25)*beam*farMist*.20*dusk;
        color*=1.-smoothstep(.24,.79,distance(v_Uv,vec2(.5,.5)))*.12*dusk;
    }
    float town=1.-smoothstep(-6.,10.,u_Camera.x/84.-u_Camera.y/42.);
    if(u_Ending==0){float gray=dot(color,weights);color=mix(color,mix(color,vec3(gray)*vec3(.82,.94,1.12),.48),town);}
    if(u_Ending==2)color=mix(color,color*vec3(1.12,1.02,.91)+vec3(.025,.014,0),town*.72);
    if(u_Ending==3)color=mix(color,color*vec3(1.08,1.06,.90)+vec3(.015,.016,0),town*.65);
	FragColor = vec4(color, 1.0);
}
)GLSL"},
{"./Shaders/Text.fs", R"GLSL(#version 330
layout(location=0) out vec4 FragColor;
in vec2 v_Uv;
in vec4 v_Tint;
uniform sampler2D u_Glyph;
uniform bool u_ColorImage;
void main() {
    vec4 sampleColor=texture(u_Glyph,v_Uv);
    FragColor=u_ColorImage ? sampleColor*v_Tint : vec4(v_Tint.rgb,v_Tint.a*sampleColor.r);
}
)GLSL"},
{"./Shaders/Character.vs", R"GLSL(#version 330 core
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
)GLSL"},
{"./Shaders/Character.fs", R"GLSL(#version 330 core
in vec3 v_Position;in vec3 v_Normal;in vec3 v_Color;in vec3 v_Surface;in vec3 v_Shadow;
in vec2 v_ProfileUV;
uniform sampler2D u_Shadow;uniform int u_ShadowPass;uniform float u_Flash;
uniform sampler2D u_Paint;
uniform bool u_Painted,u_Studio;
uniform bool u_Building;
uniform vec3 u_Pose;
out vec4 FragColor;
const float PI=3.14159265;
float shadow(vec3 n,vec3 l){
 if(any(lessThan(v_Shadow,vec3(0)))||any(greaterThan(v_Shadow,vec3(1))))return 1.;
 float result=0.,weight=0.;float bias=max(.00035,.0012*(1.-dot(n,l)));
 vec2 texel=1./vec2(textureSize(u_Shadow,0));
 for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
  float w=float((2-abs(x))*(2-abs(y)));float z=texture(u_Shadow,v_Shadow.xy+vec2(x,y)*texel).r;
  result+=(v_Shadow.z-bias>z?.16:1.)*w;weight+=w;
 }return result/weight;
}
vec3 brdf(vec3 n,vec3 v,vec3 l,vec3 base,float metal,float rough){vec3 h=normalize(v+l);float nl=max(dot(n,l),0.),nv=max(dot(n,v),.01),nh=max(dot(n,h),0.),hv=max(dot(h,v),0.);float a=rough*rough,a2=a*a;float D=a2/(PI*pow(nh*nh*(a2-1.)+1.,2.));float k=pow(rough+1.,2.)/8.;float G=nv/(nv*(1.-k)+k)*nl/(nl*(1.-k)+k);vec3 F0=mix(vec3(.04),base,metal),F=F0+(1.-F0)*pow(1.-hv,5.);return ((1.-F)*(1.-metal)*base/PI+D*G*F/max(4.*nv*nl,.001))*nl;}
void main(){if(u_ShadowPass==1){FragColor=vec4(0);return;}vec3 n=normalize(v_Normal);if(!gl_FrontFacing)n=-n;vec3 v=normalize(vec3(0,-.91,.414)),l=normalize(vec3(-.45,-.65,.85));float metal=v_Surface.x,rough=clamp(v_Surface.y,.12,.95),ao=v_Surface.z;vec3 base=v_Color;
 if(u_Painted){
  vec3 color=texture(u_Paint,v_Color.xy).rgb;
  float profile=smoothstep(.86,.997,-sin(u_Pose.x));
  color=mix(color,texture(u_Paint,v_ProfileUV).rgb,profile*(u_Studio?1.:.80));
  float bounce=clamp(dot(n,l)*.5+.5,0.,1.);
  float response=u_Studio?1.:mix(.91,1.055,bounce)*mix(.96,1.,shadow(n,l));
  FragColor=vec4(mix(min(color*response,vec3(1.)),vec3(1.),clamp(u_Flash,0.,1.)),1.);
  return;
 }
 if(u_Building){
  vec3 paint=pow(max(base,vec3(0)),vec3(1./2.2));
  float diffuse=.68+.32*max(dot(n,l),0.);
  float visibility=mix(.78,1.,shadow(n,l));
  float contact=mix(.70,1.,ao);
  vec3 halfVector=normalize(v+l);
  float gloss=pow(max(dot(n,halfVector),0.),22.)*.14+pow(max(dot(n,halfVector),0.),100.)*.065;
  float rim=pow(1.-max(dot(n,v),0.),4.)*.022;
  vec3 ceramic=paint*diffuse*visibility*contact+vec3(gloss+rim)*(1.-rough*.45);
  FragColor=vec4(ceramic,1.);
  return;
 }
 // Fine material variation at sub-millimeter scale; silhouette and broad bevels remain geometric.
 float grain=sin(v_Position.x*420.)*sin(v_Position.z*380.)*sin(v_Position.y*397.);rough=clamp(rough+grain*.022,.12,.96);
 vec3 c=brdf(n,v,l,base,metal,rough)*vec3(3.4,2.92,2.42)*shadow(n,l);
 c+=brdf(n,v,normalize(vec3(.65,.25,.7)),base,metal,rough)*vec3(.85,1.12,1.65);
 float hemi=n.z*.5+.5;vec3 env=mix(vec3(.20,.18,.16),vec3(.50,.66,.91),hemi);
 c+=base*env*(1.-metal)*.52*ao;
 // Gentle wrap light for skin: preserve cheeks without flattening leather or steel.
 float skin=(1.-metal)*smoothstep(.10,.24,base.r-base.g)*(1.-smoothstep(.60,.65,rough));
 c+=base*vec3(.30,.13,.065)*skin*max(dot(n,l)*.5+.5,0.)*ao;
 vec3 refl=reflect(-v,n);float band=pow(max(0.,1.-abs(refl.z-.45)),12.);vec3 specEnv=mix(vec3(.24,.28,.35),vec3(1.30,1.45,1.65),smoothstep(-.35,.65,refl.z));
 float softbox=pow(max(dot(refl,normalize(vec3(-.5,-.8,.08))),0.),mix(14.,3.,rough));specEnv+=vec3(1.65,1.48,1.20)*softbox;
 c+=mix(vec3(.04),base,metal)*specEnv*(.72+.50*band)*(1.-rough*.5)*ao;
 c=mix(c,vec3(1.8),clamp(u_Flash,0.,1.));
 // Filmic shoulder retains saturated fabric and broad metallic highlights.
 c=clamp((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14),0.,1.);
 c=pow(c,vec3(1./2.2));FragColor=vec4(c,1);
}
)GLSL"},
};
}
