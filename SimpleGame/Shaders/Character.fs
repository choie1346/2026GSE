#version 330 core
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
