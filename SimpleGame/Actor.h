#pragma once
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
#include <utility>
#include <array>
#include <cstdint>

class Renderer;
struct ActorPoint { float x=0, y=0; };
struct ActorRect {
    float left=0,bottom=0,right=0,top=0;
    bool Empty()const{return right<=left||top<=bottom;}
    ActorRect Translated(ActorPoint p)const{return {left+p.x,bottom+p.y,right+p.x,top+p.y};}
    ActorRect Intersect(const ActorRect& b)const{return {(std::max)(left,b.left),(std::max)(bottom,b.bottom),(std::min)(right,b.right),(std::min)(top,b.top)};}
    ActorRect Union(const ActorRect& b)const {
        if(Empty())return b;if(b.Empty())return *this;
        return {(std::min)(left,b.left),(std::min)(bottom,b.bottom),(std::max)(right,b.right),(std::max)(top,b.top)};
    }
};
// Backend abstraction keeps graph traversal testable without an OpenGL context.
class ActorClipTarget {
public:
    virtual ~ActorClipTarget()=default;
    virtual void PushClipState()=0;
    virtual void SetClipRect(const ActorRect* rect,int width,int height)=0;
    virtual void PopClipState()=0;
};
struct ActorDrawContext {
    Renderer& renderer;
    ActorPoint camera;
    int width, height;
    float time;
    ActorClipTarget* clipTarget=nullptr;
    const ActorRect* clip=nullptr; // Effective screen-space clip during this callback.
};
enum class ActorLayer { Ground, World, Effect, Overlay, UI };
enum class ActorSpace { Inherit, World, Screen };

// A placed object. Positions are local to the parent (world units, or UI pixels).
// Geometry such as a character's limbs remains part of that actor's renderer.
class Actor {
public:
    explicit Actor(std::string name="Actor", ActorPoint position={}) : name(std::move(name)), p(position) {}
    // Copying a detached prototype copies properties, never hierarchy or callbacks.
    Actor(const Actor& other) : name(other.name), p(other.p), visible(other.visible),
        enabled(other.enabled), layer(other.layer), space(other.space), drawOrder(other.drawOrder), bounds(other.bounds),
        clipRect(other.clipRect), hasBounds(other.hasBounds), hasClip(other.hasClip) {}
    Actor& operator=(const Actor&)=delete;
    virtual ~Actor() { ClearChildren(); }
    std::string name;
    ActorPoint p;
    bool visible=true, enabled=true;
    ActorLayer layer=ActorLayer::World;
    ActorSpace space=ActorSpace::Inherit;
    int drawOrder=0; // Ground pass: terrain, floor decoration, then attack indicators.
    // Pixel offsets from the projected anchor; include shadows and animation extent.
    void SetBounds(ActorRect rect){bounds=rect;hasBounds=true;++boundsRevision;}
    void ClearBounds(){hasBounds=false;++boundsRevision;}
    void SetClip(ActorRect rect){clipRect=rect;hasClip=true;}
    void ClearClip(){hasClip=false;}
    std::function<void(Actor&,float)> onUpdate;
    std::function<void(Actor&,const ActorDrawContext&)> onDraw, onShadow;
    Actor* Parent() const { return parent; }
    ActorPoint WorldPosition() const {
        ActorPoint base=parent?parent->WorldPosition():ActorPoint{};
        auto revision=parent?parent->worldRevision:0;
        if(!positionValid||cachedParent!=parent||cachedParentRevision!=revision||cachedLocal.x!=p.x||cachedLocal.y!=p.y){
            cachedWorld={base.x+p.x,base.y+p.y};cachedLocal=p;cachedParent=parent;
            cachedParentRevision=revision;positionValid=true;++worldRevision;
        }
        return cachedWorld;
    }
    bool IsVisible() const { return visible&&(!parent||parent->IsVisible()); }
    bool IsEnabled() const { return enabled&&(!parent||parent->IsEnabled()); }
    const std::vector<std::shared_ptr<Actor>>& Children() const { return children; }
    void Add(const std::shared_ptr<Actor>& child) {
        if(!child||child->parent)throw std::logic_error("Actor already attached or null");
        for(auto a=this;a;a=a->parent)if(a==child.get())throw std::logic_error("Actor cycle");
        children.push_back(child);child->parent=this;child->positionValid=false;++structureRevision;
    }
    void Remove(Actor& child) {
        auto it=std::find_if(children.begin(),children.end(),[&](const std::shared_ptr<Actor>& a){return a.get()==&child;});
        if(it!=children.end()){child.parent=nullptr;child.positionValid=false;children.erase(it);++structureRevision;}
    }
    void ClearChildren() { for(auto& child:children){child->parent=nullptr;child->positionValid=false;}children.clear();++structureRevision; }
private:
    friend class SceneGraph;
    struct Extent {ActorRect rect;bool unbounded=false;};
    ActorRect bounds,clipRect;
    bool hasBounds=false,hasClip=false;
    std::uint64_t boundsRevision=0,structureRevision=0;
    mutable bool positionValid=false;
    mutable ActorPoint cachedLocal,cachedWorld;
    mutable const Actor* cachedParent=nullptr;
    mutable std::uint64_t cachedParentRevision=0,worldRevision=0;
    std::uint64_t lastWorldRevision=0,lastBoundsRevision=0,lastStructureRevision=0;
    bool renderCacheValid=false,lastDrawable=false;
    ActorSpace resolvedSpace=ActorSpace::World;
    ActorPoint projectedAnchor;
    std::array<Extent,2> subtree;
    Actor* parent=nullptr;
    std::vector<std::shared_ptr<Actor>> children;
};

// Typed view of children owned by a graph group; references stay stable on spawn.
template<class T> class ActorCollection {
    Actor& group;
public:
    std::function<void(T&)> configure;
    explicit ActorCollection(Actor& group):group(group){}
    struct iterator {
        const ActorCollection* owner; size_t offset;
        T& operator*()const{return (*owner)[offset];}
        T* operator->()const{return &**this;}
        iterator& operator++(){++offset;return *this;}
        bool operator!=(const iterator& rhs)const{return owner!=rhs.owner||offset!=rhs.offset;}
        bool operator==(const iterator& rhs)const{return !(*this!=rhs);}
    };
    iterator begin()const{return {this,0};}
    iterator end()const{return {this,size()};}
    size_t size()const{return group.Children().size();}
    T& operator[](size_t i)const{return dynamic_cast<T&>(*group.Children().at(i));}
    void push_back(const T& value){auto a=std::make_shared<T>(value);if(configure)configure(*a);group.Add(a);}
    void clear(){group.ClearChildren();}
    iterator erase(iterator it){group.Remove(*it);return it;}
    ActorCollection& operator=(std::initializer_list<T> values){clear();for(const auto& v:values)push_back(v);return *this;}
};
