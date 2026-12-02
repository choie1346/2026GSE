// Shared procedural meshes; included after the mesh primitives in ModelCache.cpp.
void branch(Vertices& v,float x,float y,float bx,float by,float width,Color c){
    float length=std::max(.01f,std::hypot(bx-x,by-y));
    float nx=-(by-y)/length*width,ny=(bx-x)/length*width;
    triangle(v,x+nx,y+ny,x-nx,y-ny,bx-nx*.35f,by-ny*.35f,c);
    triangle(v,x+nx,y+ny,bx-nx*.35f,by-ny*.35f,bx+nx*.35f,by+ny*.35f,c);
}
void leafSpray(Vertices& v,float x,float y,float rx,float ry,Color c){
    for(int i=0;i<16;++i){
        auto edge=[&](int j){float a=j*6.2831853f/16,r=1.f+.14f*std::sin(j*4.71f+x);
            float light=.84f+.12f*std::sin(a)-.07f*std::cos(a);
            return Vertex{x+std::cos(a)*rx*r,y+std::sin(a)*ry*r,c.r*light,c.g*light,c.b*light,1};};
        v.push_back({x-rx*.15f,y+ry*.23f,c.r*1.08f,c.g*1.08f,c.b*1.08f,1});
        v.push_back(edge(i));v.push_back(edge((i+1)%16));
    }
}
void makeTree(Vertices& v,int species){
    Color bark=species==1?Color{.73f,.71f,.59f,1}:Color{.45f,.33f,.20f,1};
    for(int i=0;i<5;++i)branch(v,0,15,(i-2)*6.f,0,3,bark);
    branch(v,0,0,-2,88,6,bark);branch(v,-3,5,-5,80,1.3f,{.65f,.49f,.29f,1});
    for(int i=0;i<9;++i){float side=i%2?1.f:-1.f,y=29+i*6.f;
        branch(v,-1,y,side*(19-i*.7f),y+20,2.4f,bark);
        if(species==1)rectangle(v,0,y,8,2,{.29f,.31f,.27f,1});
    }
    // Flattened irregular leaf sprays follow branches, retaining gaps and a tapered crown.
    for(int layer=0;layer<7;++layer){
        float cy=46+layer*9.f,spread=species==2?38-layer*4.7f:40*std::sqrt(std::max(.025f,1-std::pow((layer-2)/4.f,2.f)));
        for(int i=0;i<13;++i){
            float t=i/12.f,angle=i*2.399f+layer*.8f;
            float x=(t*2-1)*spread+std::sin(angle)*3;
            float y=cy+std::sin(angle)*6;
            float lit=.80f+.22f*(1-t)+layer*.018f;
            Color leaf=species==1?Color{.46f*lit,.66f*lit,.31f*lit,1}:species==2?Color{.24f*lit,.51f*lit,.39f*lit,1}:Color{.34f*lit,.60f*lit,.27f*lit,1};
            leafSpray(v,x,y,10+std::sin(angle)*3,6+std::cos(angle)*2,leaf);
            if(i%3==0)branch(v,x-3,y+1,x+3,y+2,.5f,{.64f,.76f,.39f,1});
        }
    }
}
void makeHero(Vertices& v,int direction,int frame){
    float step=std::sin(frame*6.2831853f/8),bob=std::abs(step)*1.1f;
    bool back=direction==1,side=direction>=2;float face=direction==2?-1.f:1.f;
    Color skin={.96f,.77f,.61f,1},hair={.39f,.25f,.18f,1},coat={.36f,.65f,.82f,1};
    for(int leg=-1;leg<=1;leg+=2){
        float x=side?leg*step*3.f:leg*4.5f,y=5+leg*step*2;
        branch(v,x,22,x,y,3.4f,{.32f,.43f,.56f,1});
        oval(v,x+(side?face:0),y,4.7f,3,{.40f,.28f,.21f,1});
    }
    oval(v,0,30+bob,side?8.5f:12,14,coat);
    for(int arm=-1;arm<=1;arm+=2){
        if(side&&arm==-1)continue;
        float x=side?0.f:arm*11.f,y=24-arm*step*3;
        branch(v,x*.7f,38+bob,x,y,3.6f,coat);oval(v,x,y,3.3f,3.5f,skin);
    }
    oval(v,0,47+bob,4,5,skin);
    oval(v,0,57+bob,side?12.5f:15,15.5f,hair);
    if(!back){
        oval(v,side?face*3:0,55+bob,side?10.5f:13.4f,12.5f,skin);
        for(int eye=-1;eye<=1;eye+=2){
            if(side&&eye==-1)continue;float x=side?face*8:eye*5.f;
            oval(v,x,57+bob,2.1f,3.1f,{.10f,.14f,.18f,1});
            oval(v,x-.55f,58.2f+bob,.7f,1,{1,1,1,1});
            oval(v,side?face*8:eye*8.f,51+bob,2.4f,1.1f,{.98f,.55f,.52f,1});
        }
        if(side)oval(v,face*13,54+bob,2,2,skin);
        else oval(v,0,49+bob,1.8f,.7f,{.58f,.29f,.28f,1});
        for(int i=0;i<5;++i)oval(v,-10+i*5.f,66+bob-std::abs(i-2)*1.1f,5,4.5f,hair);
    }else{
        for(int i=0;i<6;++i)oval(v,-10+i*4.f,55+bob,4,10,{.43f,.29f,.20f,1});
        oval(v,0,31+bob,9,11,{.67f,.45f,.26f,1});
        rectangle(v,0,33+bob,13,3,{.86f,.68f,.41f,1});
    }
    // Oversized soft beret and a small leaf pin remain readable in every direction.
    oval(v,-1,70+bob,16,4,{.25f,.49f,.65f,1});
    oval(v,-3,74+bob,12,6,{.42f,.70f,.84f,1});
    oval(v,-9,78+bob,4,2,{.79f,.91f,.50f,1});
    if(!back){triangle(v,-7,42,0,34,7,42,{.98f,.81f,.43f,1});}
    float weaponX=side?face*10:15.f;
    branch(v,weaponX,18,weaponX,41,1.5f,{.77f,.87f,.91f,1});
    rectangle(v,weaponX,23,10,2.5f,{.93f,.74f,.40f,1});
}
void makeStructure(Vertices& v,int kind){
    Color stone={.65f,.70f,.65f,1},wood={.54f,.37f,.23f,1},roof={.37f,.59f,.64f,1};
    oval(v,0,0,47,17,{.61f,.68f,.57f,1});
    if(kind==0){ // Gazebo
        for(float x:{-32.f,32.f})rectangle(v,x,35,6,65,wood);
        rectangle(v,0,17,58,5,wood);
        triangle(v,-48,68,0,100,48,68,roof);
        triangle(v,-48,68,0,100,0,68,{.28f,.45f,.48f,1});
        rectangle(v,0,66,99,5,{.76f,.66f,.44f,1});
    }else if(kind==1){ // Crystal shrine
        rectangle(v,0,10,47,17,stone);rectangle(v,0,22,33,8,{.82f,.84f,.73f,1});
        triangle(v,0,76,-14,42,0,27,{.41f,.76f,.85f,1});
        triangle(v,0,76,0,27,16,43,{.72f,.98f,.94f,1});
        for(float x:{-31.f,31.f})rectangle(v,x,19,6,35,stone);
    }else if(kind==2){ // Fountain
        oval(v,0,8,37,16,stone);oval(v,0,14,30,11,{.32f,.72f,.78f,1});
        rectangle(v,0,28,11,28,stone);oval(v,0,43,19,7,{.77f,.84f,.75f,1});
        for(int i=0;i<5;++i)branch(v,0,46,(i-2)*10.f,18,1.1f,{.66f,.92f,.93f,1});
    }else if(kind==3){ // Striped market stand
        for(float x:{-32.f,32.f})rectangle(v,x,33,5,61,wood);
        rectangle(v,0,21,62,21,wood);
        for(int i=0;i<8;++i){Color c=i%2?Color{.92f,.82f,.60f,1}:Color{.68f,.44f,.62f,1};
            rectangle(v,-35+i*10.f,58,10,17,c);triangle(v,-40+i*10.f,66,-30+i*10.f,66,-25+i*10.f,83,c);}
        for(int i=0;i<7;++i)oval(v,-23+i*8.f,35,4,4,{.86f,.48f,.31f,1});
    }else if(kind==4){ // Wagon and barrels
        for(float x:{-24.f,24.f}){oval(v,x,7,10,11,{.28f,.25f,.21f,1});oval(v,x,7,6,7,wood);}
        rectangle(v,0,24,62,24,wood);rectangle(v,0,35,66,4,{.80f,.61f,.34f,1});
        for(float x:{-18.f,0.f,18.f}){oval(v,x,38,8,5,{.76f,.56f,.30f,1});rectangle(v,x,45,15,14,{.68f,.48f,.26f,1});oval(v,x,53,8,4,{.84f,.67f,.42f,1});}
    }else{ // Ancient arch, passable opening is decorative; base footprint is solid.
        for(float x:{-26.f,26.f})for(int row=0;row<6;++row)rectangle(v,x,row*11.f+5,16,10,stone);
        for(int i=0;i<9;++i){float a=i*3.14159265f/8;oval(v,std::cos(a)*26,64+std::sin(a)*23,10,8,{.76f,.79f,.68f,1});}
        for(int i=0;i<7;++i)oval(v,-28,9+i*10.f,5,7,{.43f,.62f,.31f,1});
    }
}
