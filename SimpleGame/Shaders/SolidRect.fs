#version 330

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
