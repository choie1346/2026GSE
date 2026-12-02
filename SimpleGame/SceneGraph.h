#pragma once
#include "Actor.h"
#include "Profiler.h"

class SceneGraph {
public:
    struct RenderStats {
        size_t nodesChecked=0,transformsUpdated=0,boundsUpdated=0,nodesVisited=0,subtreesCulled=0,actorsQueued=0,drawCallbacks=0,clipChanges=0;
    };
    Actor root{"Scene"};
    Actor& Create(Actor& parent,const std::string& name,ActorPoint position={}) {
        auto actor=std::make_shared<Actor>(name,position);parent.Add(actor);return *actor;
    }
    Actor& Create(const std::string& name,ActorPoint position={}) { return Create(root,name,position); }
    Actor* Find(const std::string& name)const {
        for(auto& actor:Snapshot())if(actor->name==name)return actor.get();
        return nullptr;
    }
    void Reparent(Actor& actor,Actor& parent) {
        if(&actor==&root||!Contains(actor)||!Contains(parent))throw std::logic_error("Actor outside scene");
        for(auto a=&parent;a;a=a->Parent())if(a==&actor)throw std::logic_error("Actor cycle");
        auto old=actor.Parent();
        for(auto child:old->Children())if(child.get()==&actor){old->Remove(actor);parent.Add(child);return;}
    }
    void Update(float dt) {
        PERF_SCOPE("scene.update");
        prepared=false;
        std::vector<std::shared_ptr<Actor>> actors;CollectUpdates(root,actors);
        Performance::Profiler::Get().Count("scene.update_callbacks",double(actors.size()));
        for(auto& a:actors)if(Contains(*a)&&a->IsEnabled()&&a->onUpdate){
            if(Performance::Profiler::Get().Detailed()){Performance::Scope timing("actor.update."+a->name);a->onUpdate(*a,dt);}else a->onUpdate(*a,dt);
        }
    }
    // Call once after simulation, before the first pass. Mutations in draw callbacks
    // are reflected next PrepareRender; removal/visibility still cancel queued draws.
    void PrepareRender(const ActorDrawContext& context) {
        PERF_SCOPE("scene.prepare_render");
        stats={};for(auto& queue:queues)queue.clear();
        {PERF_SCOPE("scene.sync_bounds");Sync(root,ActorSpace::World);}
        ActorRect viewport{-context.width*.5f,-context.height*.5f,context.width*.5f,context.height*.5f};
        {PERF_SCOPE("scene.cull_collect");Visit(root,nullptr,viewport,context,false);}
        auto& ground=queues[static_cast<size_t>(ActorLayer::Ground)];
        std::stable_sort(ground.begin(),ground.end(),[](const Entry& a,const Entry& b){return a.actor->drawOrder<b.actor->drawOrder;});
        auto& world=queues[static_cast<size_t>(ActorLayer::World)];
        {PERF_SCOPE("scene.depth_sort");std::stable_sort(world.begin(),world.end(),[](const Entry& a,const Entry& b){return a.depth<b.depth;});}
        auto& perf=Performance::Profiler::Get();
        perf.Gauge("scene.nodes_checked",double(stats.nodesChecked));perf.Gauge("scene.nodes_visited",double(stats.nodesVisited));
        perf.Gauge("scene.subtrees_culled",double(stats.subtreesCulled));perf.Gauge("scene.actors_queued",double(stats.actorsQueued));
        perf.Gauge("scene.transforms_updated",double(stats.transformsUpdated));perf.Gauge("scene.bounds_updated",double(stats.boundsUpdated));
        prepared=true;
    }
    const RenderStats& Stats()const{return stats;}
    void Draw(ActorLayer layer,const ActorDrawContext& context) {
        const char* names[]={"ground","world","effect","overlay","ui"};
        Performance::Scope timing(std::string("render.queue.")+names[static_cast<size_t>(layer)]);
        if(!prepared)PrepareRender(context);
        struct ClipScope {
            ActorClipTarget* target;
            explicit ClipScope(ActorClipTarget* target):target(target){if(target)target->PushClipState();}
            ~ClipScope(){if(target)target->PopClipState();}
        } scope(context.clipTarget);
        const auto& queue=queues[static_cast<size_t>(layer)];
        bool clipInitialized=false,lastClipped=false;ActorRect lastClip{};
        auto draw=[&](const Entry& entry,bool shadow){
            auto& a=*entry.actor;if(!Contains(a)||!a.IsVisible())return;
            const auto& callback=shadow?a.onShadow:a.onDraw;if(!callback)return;
            ActorDrawContext clipped=context;clipped.clip=entry.clipped?&entry.clip:nullptr;
            bool clipChanged=!clipInitialized||entry.clipped!=lastClipped||
                (entry.clipped&&(entry.clip.left!=lastClip.left||entry.clip.bottom!=lastClip.bottom||entry.clip.right!=lastClip.right||entry.clip.top!=lastClip.top));
            if(context.clipTarget&&clipChanged){
                context.clipTarget->SetClipRect(clipped.clip,context.width,context.height);++stats.clipChanges;
                clipInitialized=true;lastClipped=entry.clipped;lastClip=entry.clip;
            }
            if(Performance::Profiler::Get().Detailed()){Performance::Scope actorTiming(std::string(shadow?"actor.shadow.":"actor.draw.")+a.name);callback(a,clipped);}else callback(a,clipped);
            ++stats.drawCallbacks;
        };
        if(layer==ActorLayer::World)for(const auto& entry:queue)draw(entry,true);
        for(const auto& entry:queue)draw(entry,false);
    }
private:
    struct Entry {std::shared_ptr<Actor> actor;ActorRect clip;bool clipped;float depth;};
    std::array<std::vector<Entry>,5> queues;
    RenderStats stats;
    bool prepared=false;
    bool Contains(const Actor& actor)const {auto a=&actor;while(a->Parent())a=a->Parent();return a==&root;}
    bool Sync(Actor& a,ActorSpace parentSpace) {
        ++stats.nodesChecked;
        auto p=a.WorldPosition();
        auto space=a.space==ActorSpace::Inherit?parentSpace:a.space;
        bool drawable=bool(a.onDraw)||bool(a.onShadow);
        bool changed=!a.renderCacheValid||a.lastWorldRevision!=a.worldRevision||a.lastBoundsRevision!=a.boundsRevision||
            a.lastStructureRevision!=a.structureRevision||a.resolvedSpace!=space||a.lastDrawable!=drawable;
        if(!a.renderCacheValid||a.lastWorldRevision!=a.worldRevision)++stats.transformsUpdated;
        for(auto& child:a.Children())if(Sync(*child,space))changed=true;
        if(changed){
            ++stats.boundsUpdated;
            a.resolvedSpace=space;
            a.projectedAnchor=space==ActorSpace::Screen?p:ActorPoint{(p.x-p.y)*42.f,-(p.x+p.y)*21.f};
            a.subtree={};
            if(drawable){auto& extent=a.subtree[space==ActorSpace::Screen?1:0];
                extent.unbounded=!a.hasBounds;if(a.hasBounds)extent.rect=a.bounds.Translated(a.projectedAnchor);}
            for(const auto& child:a.Children())for(size_t i=0;i<2;++i){
                a.subtree[i].rect=a.subtree[i].rect.Union(child->subtree[i].rect);
                a.subtree[i].unbounded=a.subtree[i].unbounded||child->subtree[i].unbounded;
            }
            a.lastWorldRevision=a.worldRevision;a.lastBoundsRevision=a.boundsRevision;a.lastStructureRevision=a.structureRevision;
            a.lastDrawable=drawable;a.renderCacheValid=true;
        }
        return changed;
    }
    static ActorPoint ScreenAnchor(const Actor& a,const ActorDrawContext& context){
        auto p=a.projectedAnchor;if(a.resolvedSpace==ActorSpace::World){p.x-=context.camera.x;p.y-=context.camera.y;}return p;
    }
    void Visit(Actor& a,const std::shared_ptr<Actor>& owner,ActorRect clip,const ActorDrawContext& context,bool clipped) {
        ++stats.nodesVisited;
        if(!a.visible){++stats.subtreesCulled;return;}
        if(a.hasClip){clip=clip.Intersect(a.clipRect.Translated(ScreenAnchor(a,context)));clipped=true;}
        if(clip.Empty()){++stats.subtreesCulled;return;}
        bool intersects=false;
        for(size_t i=0;i<2;++i){auto rect=a.subtree[i].rect;
            if(i==0)rect=rect.Translated({-context.camera.x,-context.camera.y});
            if(a.subtree[i].unbounded||!rect.Intersect(clip).Empty())intersects=true;
        }
        if(!intersects){++stats.subtreesCulled;return;}
        if(owner&&(a.onDraw||a.onShadow)&&(!a.hasBounds||!a.bounds.Translated(ScreenAnchor(a,context)).Intersect(clip).Empty())){
            auto p=a.cachedWorld;
            queues[static_cast<size_t>(a.layer)].push_back({owner,clip,clipped,p.x+p.y});++stats.actorsQueued;
        }
        for(const auto& child:a.Children())Visit(*child,child,clip,context,clipped);
    }
    static void CollectUpdates(const Actor& parent,std::vector<std::shared_ptr<Actor>>& result){
        if(!parent.enabled)return;
        for(const auto& child:parent.Children()){if(child->onUpdate)result.push_back(child);CollectUpdates(*child,result);}
    }
    static void Collect(const Actor& parent,std::vector<std::shared_ptr<Actor>>& result) {
        for(const auto& child:parent.Children()){result.push_back(child);Collect(*child,result);}
    }
    std::vector<std::shared_ptr<Actor>> Snapshot()const {
        std::vector<std::shared_ptr<Actor>> result;Collect(root,result);return result;
    }
};
