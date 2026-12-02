#include "../SimpleGame/SceneGraph.h"
#include <cassert>
#include <iostream>
class Renderer {};
struct TestClipTarget:ActorClipTarget {
    int depth=0,sets=0;
    ActorRect last{};bool clipped=false;
    void PushClipState()override{++depth;}
    void SetClipRect(const ActorRect* rect,int,int)override{++sets;clipped=rect!=nullptr;if(rect)last=*rect;}
    void PopClipState()override{--depth;}
};

int main() {
    SceneGraph scene;
    auto& group=scene.Create("Group",{10,20});
    auto& child=scene.Create(group,"Child",{2,3});
    assert(child.WorldPosition().x==12&&child.WorldPosition().y==23);
    group.p={30,40};assert(child.WorldPosition().x==32);
    int updates=0,draws=0;
    child.onUpdate=[&](Actor&,float){++updates;};
    child.onDraw=[&](Actor&,const ActorDrawContext&){++draws;};
    Renderer renderer;ActorDrawContext context{renderer,{},800,600,0};
    group.enabled=false;scene.Update(.1f);assert(updates==0);
    group.enabled=true;scene.Update(.1f);assert(updates==1);
    group.visible=false;scene.PrepareRender(context);scene.Draw(ActorLayer::World,context);assert(draws==0);
    group.visible=true;scene.PrepareRender(context);scene.Draw(ActorLayer::World,context);assert(draws==1);
    bool rejected=false;try{scene.Reparent(group,child);}catch(const std::logic_error&){rejected=true;}
    assert(rejected&&child.Parent()==&group&&group.Parent()==&scene.root);
    scene.Reparent(child,scene.root);assert(child.WorldPosition().x==2);
    assert(scene.Find("Child")==&child);

    std::vector<int> order;
    child.onDraw=[&](Actor&,const ActorDrawContext&){order.push_back(2);};
    auto& front=scene.Create("Front",{0,0});
    front.onDraw=[&](Actor&,const ActorDrawContext&){order.push_back(1);};
    scene.PrepareRender(context);scene.Draw(ActorLayer::World,context);assert((order==std::vector<int>{1,2}));
    child.layer=ActorLayer::UI;order.clear();scene.PrepareRender(context);scene.Draw(ActorLayer::World,context);assert((order==std::vector<int>{1}));

    SceneGraph lifecycle;
    int removedUpdates=0,newUpdates=0;
    auto& first=lifecycle.Create("First");
    auto& removed=lifecycle.Create("Removed");
    auto& descendant=lifecycle.Create(removed,"Descendant");
    descendant.onUpdate=[&](Actor&,float){++removedUpdates;};
    removed.onUpdate=[&](Actor&,float){++removedUpdates;};
    first.onUpdate=[&](Actor& a,float){
        lifecycle.root.Remove(removed);
        auto& spawned=lifecycle.Create("Spawned");spawned.onUpdate=[&](Actor&,float){++newUpdates;};
        a.Parent()->Remove(a);
    };
    lifecycle.Update(.1f);assert(removedUpdates==0&&newUpdates==0);
    lifecycle.Update(.1f);assert(newUpdates==1);
    assert(!lifecycle.Find("Removed")&&!lifecycle.Find("First"));
    for(int i=0;i<20;++i){auto& a=lifecycle.Create("Temporary");lifecycle.Create(a,"Effect");lifecycle.root.ClearChildren();assert(lifecycle.root.Children().empty());}

    struct TestActor:Actor {int hp=10;};
    ActorCollection<TestActor> typed{group};
    typed.push_back(TestActor{});auto* stable=&typed[0];
    for(int i=0;i<100;++i)typed.push_back(TestActor{});
    assert(&typed[0]==stable&&typed.size()==101);
    typed.erase(typed.begin());assert(typed.size()==100);typed.clear();assert(group.Children().empty());
    // Offscreen chunks are rejected without visiting their thousand descendants.
    SceneGraph optimized;
    auto& offscreen=optimized.Create("Offscreen",{100,100});
    int rendered=0;
    for(int i=0;i<1000;++i){auto& a=optimized.Create(offscreen,"Leaf");a.SetBounds({-10,-10,10,10});
        a.onDraw=[&](Actor&,const ActorDrawContext&){++rendered;};}
    auto& onscreen=optimized.Create("Onscreen");onscreen.SetBounds({-10,-10,10,10});
    onscreen.onDraw=[&](Actor&,const ActorDrawContext&){++rendered;};
    optimized.PrepareRender(context);assert(optimized.Stats().nodesVisited==3&&optimized.Stats().actorsQueued==1);
    optimized.Draw(ActorLayer::World,context);assert(rendered==1);
    optimized.PrepareRender(context);assert(optimized.Stats().boundsUpdated==0&&optimized.Stats().transformsUpdated==0);
    onscreen.p={1,0};optimized.PrepareRender(context);
    assert(optimized.Stats().transformsUpdated==1&&optimized.Stats().boundsUpdated==2);
    offscreen.p={0,0};optimized.PrepareRender(context);assert(optimized.Stats().actorsQueued==1001);
    optimized.root.Remove(offscreen);optimized.PrepareRender(context);assert(optimized.Stats().actorsQueued==1);

    SceneGraph clips;
    auto& panel=clips.Create("Panel",{10,20});panel.space=ActorSpace::Screen;panel.SetClip({0,0,100,100});
    auto& inner=clips.Create(panel,"Inner",{50,30});inner.SetClip({0,0,100,100});
    auto& content=clips.Create(inner,"Content");content.SetBounds({-10,-10,200,200});content.layer=ActorLayer::UI;
    TestClipTarget target;auto clippedContext=context;clippedContext.clipTarget=&target;
    int clipDraws=0;
    content.onDraw=[&](Actor&,const ActorDrawContext& c){++clipDraws;assert(c.clip&&target.clipped);
        assert(c.clip->left==60&&c.clip->bottom==50&&c.clip->right==110&&c.clip->top==120);
        assert(target.last.left==60&&target.last.right==110);};
    clips.PrepareRender(clippedContext);clips.Draw(ActorLayer::UI,clippedContext);assert(clipDraws==1&&target.depth==0);
    // A camera change affects world objects, but never a screen-space panel.
    clippedContext.camera={999,999};clips.PrepareRender(clippedContext);clips.Draw(ActorLayer::UI,clippedContext);assert(clipDraws==2);
    inner.SetClip({200,200,300,300});clips.PrepareRender(clippedContext);clips.Draw(ActorLayer::UI,clippedContext);assert(clipDraws==2);
    inner.SetClip({0,0,0,0});clips.PrepareRender(clippedContext);assert(clips.Stats().actorsQueued==0);
    inner.ClearClip();panel.ClearClip();content.onDraw=[&](Actor&,const ActorDrawContext& c){assert(!c.clip);};
    clips.PrepareRender(clippedContext);clips.Draw(ActorLayer::UI,clippedContext);assert(!target.clipped&&target.depth==0);
    content.onDraw=[](Actor&,const ActorDrawContext&){throw std::runtime_error("draw failure");};
    clips.PrepareRender(clippedContext);try{clips.Draw(ActorLayer::UI,clippedContext);assert(false);}catch(const std::runtime_error&){}
    assert(target.depth==0);

    // A parent's own bounds must not cut off an overflowing child.
    SceneGraph overflow;
    auto& small=overflow.Create("Small",{20,20});small.SetBounds({-1,-1,1,1});small.onDraw=[](Actor&,const ActorDrawContext&){};
    auto& large=overflow.Create(small,"Large",{-20,-20});large.SetBounds({-30,-30,30,30});large.layer=ActorLayer::Effect;
    large.onDraw=[&](Actor&,const ActorDrawContext&){++rendered;};
    overflow.PrepareRender(context);assert(overflow.Stats().actorsQueued==1);
    // Missing bounds are conservatively unbounded, never accidentally culled.
    large.ClearBounds();large.p={1000,1000};overflow.PrepareRender(context);assert(overflow.Stats().actorsQueued==1);
    large.SetBounds({-5,-5,5,5});overflow.PrepareRender(context);assert(overflow.Stats().actorsQueued==0);
    auto movedCamera=context;movedCamera.camera={0,-42840};overflow.PrepareRender(movedCamera);assert(overflow.Stats().actorsQueued==1);
    auto smallViewport=context;smallViewport.width=20;smallViewport.height=20;
    onscreen.p={1,0};optimized.PrepareRender(smallViewport);assert(optimized.Stats().actorsQueued==0);
    optimized.PrepareRender(context);assert(optimized.Stats().actorsQueued==1);
    assert(optimized.Stats().boundsUpdated==0); // Resize only changes visibility.

    // Depth sorting must retain each item's inherited clip, not traversal state.
    SceneGraph sortedClips;std::vector<float> clipOrder;
    auto& firstClip=sortedClips.Create("FirstClip");firstClip.space=ActorSpace::Screen;firstClip.SetClip({-90,-90,90,90});
    auto& secondClip=sortedClips.Create("SecondClip");secondClip.space=ActorSpace::Screen;secondClip.SetClip({-80,-80,80,80});
    auto addClipped=[&](Actor& parent,float depth){auto& a=sortedClips.Create(parent,"Sorted",{depth,0});a.SetBounds({-1,-1,1,1});
        a.onDraw=[&](Actor&,const ActorDrawContext& c){assert(c.clip);clipOrder.push_back(c.clip->left);};};
    addClipped(firstClip,1);addClipped(firstClip,3);addClipped(secondClip,2);
    sortedClips.PrepareRender(clippedContext);sortedClips.Draw(ActorLayer::World,clippedContext);
    assert((clipOrder==std::vector<float>{-90,-80,-90}));
    assert(target.depth==0);
    // A walkable ruin floor stays beneath a moving player on either side of its anchor.
    SceneGraph ruins;std::vector<int> ruinOrder;
    auto& arch=ruins.Create("Arch",{0,0});arch.onDraw=[&](Actor&,const ActorDrawContext&){ruinOrder.push_back(2);};
    auto& floor=ruins.Create(arch,"Terrace");floor.layer=ActorLayer::Ground;floor.onDraw=[&](Actor&,const ActorDrawContext&){ruinOrder.push_back(0);};
    auto& terrain=ruins.Create("Terrain");terrain.layer=ActorLayer::Ground;terrain.drawOrder=-100;terrain.onDraw=[&](Actor&,const ActorDrawContext&){ruinOrder.push_back(3);};
    auto& hero=ruins.Create("Player");hero.onDraw=[&](Actor&,const ActorDrawContext&){ruinOrder.push_back(1);};
    for(auto position:{ActorPoint{-1,-1},ActorPoint{1,1},ActorPoint{-1,1},ActorPoint{1,-1}}){
        hero.p=position;ruinOrder.clear();ruins.PrepareRender(context);ruins.Draw(ActorLayer::Ground,context);ruins.Draw(ActorLayer::World,context);
        assert(ruinOrder.size()==4&&ruinOrder[0]==3&&ruinOrder[1]==0);
        assert(std::find(ruinOrder.begin(),ruinOrder.end(),1)>ruinOrder.begin()+1);
    }
    std::cout<<"SceneGraph tests passed (hierarchy, lifetime, clips, culling, cache, render queues, walkable ruin floor)\n";
}
