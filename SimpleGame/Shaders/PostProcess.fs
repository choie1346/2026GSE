#version 330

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
