#pragma once

#include "gameplay/simulation/DevelopmentSupportFixture.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <span>
#include <string>
#include <vector>

namespace horde::gameplay::simulation
{
// Immutable CPU authority built from the same world-space triangles admitted by
// the renderer. Owns no GPU handles. Publication/readiness stays with the zone
// owner; preparation alone must never switch live player support.
class TriangleSupportSurface
{
public:
    using Point=std::array<float,3>;
    struct Triangle { std::array<Point,3> points; SupportSurface surface=SupportSurface::Earth; };
    struct Sample
    {
        bool found=false, walkable=false;
        float worldY=0;
        Point normal{};
        SupportSurface surface=SupportSurface::Earth;
        std::uint32_t triangle=0;
        std::uint32_t testedTriangles=0;
    };
    static constexpr float kMaximumWalkableSlope=.65f;
    // Budget the obstruction lane against the original full-face layout:
    // triangle, normal and order entry per face, plus the two bounds and four
    // uint32 fields in each original node. Keep that reference independent of
    // the compact layout so unused retained bytes can hold more exact faces.
    static constexpr std::size_t kMaximumTriangles=163840;
    static std::size_t NonWalkableCapacity(std::size_t groundAndStepCount)
    {
        if(groundAndStepCount>=kMaximumTriangles)return 0;
        const auto original=kMaximumTriangles-groundAndStepCount;
        constexpr auto referenceNodeBytes=2*sizeof(Point)+4*sizeof(std::uint32_t);
        constexpr auto referenceFaceBytes=sizeof(Triangle)+sizeof(Point)+sizeof(std::uint32_t);
        const auto budget=original*referenceFaceBytes+NodeCount(original)*referenceNodeBytes;
        // Median splits grow the node allocation in steps. Find the largest
        // exact face set whose compact BVH and face payload fit that budget.
        auto low=original, high=budget/sizeof(Triangle);
        while(low<high) {
            const auto count=low+(high-low+1)/2;
            const auto cost=count*sizeof(Triangle)+NodeCount(count)*sizeof(Node);
            if(cost<=budget) low=count;
            else high=count-1;
        }
        return low;
    }
    static constexpr std::size_t kMaximumSweepIntervals=512;
    static std::shared_ptr<const TriangleSupportSurface> Build(std::span<const Triangle> input,
                                                              std::string& diagnostic)
    {
        return BuildSurface(input,diagnostic);
    }

    // Preserve the exact existing triangle IDs and auxiliary solids. Walkable
    // additions must use the same triangles as their rendered surfaces.
    static std::shared_ptr<const TriangleSupportSurface> WithAdditionalGroundGeometry(
        const TriangleSupportSurface& terrain,std::span<const Triangle> input,std::string& diagnostic)
    {
        const auto supportCount=terrain.TriangleCount()+terrain.StepTriangleCount();
        if(input.empty() || input.size()>kMaximumTriangles-supportCount ||
           terrain.NonWalkableTriangleCount()>NonWalkableCapacity(supportCount+input.size())) {
            diagnostic="Additional ground geometry is empty or exceeds bounded intake.";return {};
        }
        std::vector<Triangle> triangles;
        triangles.reserve(terrain.TriangleCount()+input.size());
        triangles.insert(triangles.end(),terrain.triangles_.begin(),terrain.triangles_.end());
        triangles.insert(triangles.end(),input.begin(),input.end());
        auto merged=BuildSurface(triangles,diagnostic);
        if(!merged)return {};
        for(std::size_t i=terrain.TriangleCount();i<merged->normals_.size();++i) {
            const auto& n=merged->normals_[i];
            if(n[1]<=1e-7f || std::hypot(n[0],n[2])>kMaximumWalkableSlope*n[1]+1e-7f) {
                diagnostic="An additional ground triangle faces down or exceeds the walkable slope.";return {};
            }
        }
        merged->nonWalkable_=terrain.nonWalkable_;
        merged->steps_=terrain.steps_;
        merged->hingedContact_=terrain.hingedContact_;
        return merged;
    }

private:
    static constexpr std::size_t kLeafTriangleLimit=8;
    static std::shared_ptr<TriangleSupportSurface> BuildSurface(std::span<const Triangle> input,
                                                               std::string& diagnostic,bool obstructionOnly=false)
    {
        if(input.empty() || input.size()>(obstructionOnly?NonWalkableCapacity(0):kMaximumTriangles)) {
            diagnostic="Terrain support triangle count is outside bounded intake capacity.";return {};
        }
        auto result=std::shared_ptr<TriangleSupportSurface>(new TriangleSupportSurface);
        result->triangles_.assign(input.begin(),input.end());
        if(!obstructionOnly)result->normals_.reserve(input.size());
        for(const auto& triangle:input) {
            for(const auto& p:triangle.points) for(float c:p)
                if(!std::isfinite(c)||std::abs(c)>1000000.f) {
                    diagnostic="Terrain support contains a nonfinite or unbounded coordinate.";return {};
                }
            if(triangle.surface!=SupportSurface::Stone && triangle.surface!=SupportSurface::Earth &&
               triangle.surface!=SupportSurface::Wood) {
                diagnostic="Terrain support surface classification is invalid.";return {};
            }
            const auto a=triangle.points[0],b=triangle.points[1],c=triangle.points[2];
            const double ux=double(b[0])-a[0],uy=double(b[1])-a[1],uz=double(b[2])-a[2],
                         vx=double(c[0])-a[0],vy=double(c[1])-a[1],vz=double(c[2])-a[2];
            const double nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
            const double length=std::sqrt(nx*nx+ny*ny+nz*nz);
            if(!std::isfinite(length)||length<=1e-10) {
                diagnostic="Terrain support contains a degenerate triangle.";return {};
            }
            if(!obstructionOnly)result->normals_.push_back({float(nx/length),float(ny/length),float(nz/length)});
        }
        result->order_.resize(input.size());
        std::iota(result->order_.begin(),result->order_.end(),0u);
        result->nodes_.reserve(NodeCount(input.size()));
        result->BuildNode(0,static_cast<std::uint32_t>(input.size()));
        if(obstructionOnly)result->StoreNonWalkableFacesInLeafOrder();
        diagnostic.clear();return result;
    }

    void StoreNonWalkableFacesInLeafOrder()
    {
        // Leaf ranges already refer to positions in the permutation. Apply it
        // in place and release it. Obstruction queries have no source-face ID.
        for(std::uint32_t start=0;start<order_.size();++start) {
            if(order_[start]==start)continue;
            const auto first=triangles_[start];
            auto destination=start;
            auto source=order_[destination];
            while(source!=start) {
                triangles_[destination]=triangles_[source];
                order_[destination]=destination;
                destination=source;
                source=order_[destination];
            }
            triangles_[destination]=first;
            order_[destination]=destination;
        }
        std::vector<std::uint32_t>{}.swap(order_);
    }

public:
    Sample Query(float x,float z,float minimumY=-1000000.f,float maximumY=1000000.f) const
    {
        Sample result;
        if(!std::isfinite(x)||!std::isfinite(z)||!std::isfinite(minimumY)||
           !std::isfinite(maximumY)||minimumY>maximumY) return result;
        QueryNode(0,x,z,minimumY,maximumY,result);return result;
    }
    // Nonwalkable props share immutable publication/lifetime with this ground,
    // while their top faces never become support samples or tree root heights.
    static std::shared_ptr<const TriangleSupportSurface> WithNonWalkableGeometry(
        const TriangleSupportSurface& ground, std::span<const Triangle> input, std::string& diagnostic)
    {
        if(ground.nonWalkable_ || input.size()>NonWalkableCapacity(ground.TriangleCount()+ground.StepTriangleCount())) {
            diagnostic="Nonwalkable geometry was already attached or exceeds bounded intake.";return {};
        }
        auto contact=BuildSurface(input,diagnostic,true);
        if(!contact)return {};
        auto result=std::shared_ptr<TriangleSupportSurface>(new TriangleSupportSurface(ground));
        result->nonWalkable_=std::move(contact);diagnostic.clear();return result;
    }
    bool NonWalkableVolumeClear(float x0,float z0,float x1,float z1,float y0,float y1,float radius) const {
        return UnsteppableVolumeClear(x0,z0,x1,z1,y0,y1,radius)&&
            StepVolumeClear(x0,z0,x1,z1,y0,y1,radius);
    }
    // Explicit authored step geometry remains solid to held props and legacy
    // movement. Only the locomotion resolver may consider its eligible tops.
    // Bare Query() and tree/root placement never observe this separate lane.
    static std::shared_ptr<const TriangleSupportSurface> WithStepGeometry(
        const TriangleSupportSurface& ground,std::span<const Triangle> input,std::string& diagnostic)
    {
        if(ground.steps_ || input.empty() || input.size()>kMaximumTriangles-ground.TriangleCount() ||
           ground.NonWalkableTriangleCount()>NonWalkableCapacity(ground.TriangleCount()+input.size())) {
            diagnostic="Step geometry is empty, already attached or exceeds bounded intake.";return {};
        }
        auto steps=Build(input,diagnostic);
        if(!steps)return {};
        auto result=std::shared_ptr<TriangleSupportSurface>(new TriangleSupportSurface(ground));
        result->steps_=std::move(steps);diagnostic.clear();return result;
    }
    std::size_t StepTriangleCount() const {return steps_?steps_->TriangleCount():0;}
    bool UnsteppableVolumeClear(float x0,float z0,float x1,float z1,float y0,float y1,float radius) const {
        return ValidVolume(x0,z0,x1,z1,y0,y1,radius)&&
            (!nonWalkable_ || nonWalkable_->HorizontalVolumeClear(x0,z0,x1,z1,y0,y1,radius));
    }
    bool StepVolumeClear(float x0,float z0,float x1,float z1,float y0,float y1,float radius) const {
        return ValidVolume(x0,z0,x1,z1,y0,y1,radius)&&
            (!steps_ || steps_->HorizontalVolumeClear(x0,z0,x1,z1,y0,y1,radius));
    }
    // Highest eligible upward face touched by the swept circular footprint.
    // worldY is the conservative maximum of the height-clipped face, not a
    // point sample or a full capsule/grounded-landing certificate. GroundSweep
    // and body/headroom clearance remain independent admission requirements.
    Sample StepSupport(float fromX,float fromZ,float toX,float toZ,
                       float minimumY,float maximumY,float radius) const
    {
        Sample result;
        if(!steps_ || !ValidVolume(fromX,fromZ,toX,toZ,minimumY,maximumY,radius))return result;
        steps_->StepSupportNode(0,fromX,fromZ,toX,toZ,minimumY,maximumY,radius,result);
        return result;
    }
    // Append real imported prop triangles without replacing earlier contact or
    // promoting their tops to ground. Both generations stay immutable.
    static std::shared_ptr<const TriangleSupportSurface> WithAdditionalNonWalkableGeometry(
        const TriangleSupportSurface& ground, std::span<const Triangle> input, std::string& diagnostic)
    {
        const auto oldCount=ground.NonWalkableTriangleCount();
        const auto capacity=NonWalkableCapacity(ground.TriangleCount()+ground.StepTriangleCount());
        if(input.empty() || input.size()>capacity-oldCount) {
            diagnostic="Additional nonwalkable geometry is empty or exceeds bounded intake.";return {};
        }
        std::vector<Triangle> combined;
        combined.reserve(oldCount+input.size());
        if(ground.nonWalkable_)combined=ground.nonWalkable_->triangles_;
        combined.insert(combined.end(),input.begin(),input.end());
        auto contact=BuildSurface(combined,diagnostic,true);
        if(!contact)return {};
        auto result=std::shared_ptr<TriangleSupportSurface>(new TriangleSupportSurface(ground));
        result->nonWalkable_=std::move(contact);diagnostic.clear();return result;
    }
    enum class HingedPart { WaysideCover, TavernDoor };

    // Keep small local-space contact separate from immutable world solids.
    static std::shared_ptr<const TriangleSupportSurface> WithHingedContact(
        const TriangleSupportSurface& ground,std::span<const Triangle> input,std::string& diagnostic,
        HingedPart part=HingedPart::WaysideCover)
    {
        const auto index=static_cast<std::size_t>(part);
        const std::size_t limit=part==HingedPart::WaysideCover?64:288;
        if(ground.hingedContact_[index] || input.empty() || input.size()>limit) {
            diagnostic="Hinged contact is empty, already attached or exceeds its intake bound.";return {};
        }
        auto contact=Build(input,diagnostic);
        if(!contact)return {};
        auto result=std::shared_ptr<TriangleSupportSurface>(new TriangleSupportSurface(ground));
        result->hingedContact_[index]=std::move(contact);
        return result;
    }
    const TriangleSupportSurface* HingedContact(HingedPart part=HingedPart::WaysideCover) const {
        return hingedContact_[static_cast<std::size_t>(part)].get();
    }
    std::size_t NonWalkableTriangleCount() const {return nonWalkable_?nonWalkable_->TriangleCount():0;}
    // Collision query for an elevated horizontal volume, independent of ground
    // eligibility. Empty space over a hole is clear; upward/downward and steep
    // imported faces within the height band are solids. This is a fixed-height
    // swept cylinder, not a general rotating item or character physics solver.
    bool HorizontalVolumeClear(float fromX,float fromZ,float toX,float toZ,
                               float minimumY,float maximumY,float radius) const
    {
        if(!ValidVolume(fromX,fromZ,toX,toZ,minimumY,maximumY,radius))return false;
        return HorizontalVolumeNodeClear(0,fromX,fromZ,toX,toZ,minimumY,maximumY,radius);
    }
    // Carry lookahead extends beyond the held geometry. The upward continuation
    // of the player's current floor is not an obstacle in that lookahead.
    // Only walkable faces can use the rising floor band; other faces keep the
    // fixed limits. Raised ground above the local slope still obstructs carry.
    bool HorizontalCarryVolumeClear(float fromX,float fromZ,float toX,float toZ,
                                    float minimumY,float maximumY,float radius) const
    {
        if(!ValidVolume(fromX,fromZ,toX,toZ,minimumY,maximumY,radius))return false;
        if(HorizontalVolumeNodeClear(0,fromX,fromZ,toX,toZ,minimumY,maximumY,radius))return true;
        const float dx=toX-fromX,dz=toZ-fromZ;
        const float length=std::hypot(dx,dz);
        if(length<=1e-6f)return false;
        const auto floor=Query(fromX,fromZ);
        if(!floor.found||!floor.walkable)return false;
        const float unitX=dx/length,unitZ=dz/length;
        const float rise=-(floor.normal[0]*unitX+floor.normal[2]*unitZ)/floor.normal[1];
        if(rise<=0.f)return false;
        return HorizontalVolumeNodeClear(0,fromX,fromZ,toX,toZ,minimumY,maximumY,radius,
            minimumY,{rise*unitX,rise*unitZ});
    }
    // Terrain-only body sweep with a conservative floor-band exemption.
    // Upward walkable faces are clipped to the part above the footprint's
    // permitted slope band. Remote high vertices cannot block local ground
    // contact. Vertical/steep/downward faces retain the full body band.
    // Attached prop/step lanes require their separate clearance queries.
    bool HorizontalBodyVolumeClear(float fromX,float fromZ,float toX,float toZ,
                                   float footY,float bodyHeight,float radius) const
    {
        if(!std::isfinite(footY)||!std::isfinite(bodyHeight)||bodyHeight<.5f||bodyHeight>2.5f ||
           !ValidVolume(fromX,fromZ,toX,toZ,footY+.001f,footY+bodyHeight,radius))return false;
        return HorizontalVolumeNodeClear(0,fromX,fromZ,toX,toZ,footY+.001f,footY+bodyHeight,radius,
            footY+radius*kMaximumWalkableSlope+.001f);
    }
    // Ground-footprint sweep only. Authored obstacle/body-clearance tests remain
    // separate; this cannot certify capsule clearance under branches or roofs.
    bool GroundSweep(float fromX,float fromZ,float toX,float toZ,float supportY,
                     float radius,float maximumStep=.18f) const
    {
        if(!std::isfinite(fromX)||!std::isfinite(fromZ)||!std::isfinite(toX)||!std::isfinite(toZ)||
           !std::isfinite(supportY)||!std::isfinite(radius)||radius<=0||radius>2||
           !std::isfinite(maximumStep)||maximumStep<=0||maximumStep>1) return false;
        const float distance=std::hypot(toX-fromX,toZ-fromZ);
        if(!std::isfinite(distance)||distance>16) return false;
        // Nine support probes are the established footprint approximation, not
        // a full swept capsule. Each probe must now have continuous triangle
        // coverage: arbitrarily thin cracks cannot hide between time samples.
        for(int probe=-1;probe<8;++probe) {
            const float angle=float(probe)*.785398163397f;
            const float dx=probe<0?0:radius*std::cos(angle),dz=probe<0?0:radius*std::sin(angle);
            if(!ContinuousSupport(fromX+dx,fromZ+dz,toX+dx,toZ+dz,maximumStep)) return false;
        }
        const int steps=std::max(1,static_cast<int>(std::ceil(distance/.1f)));
        float previousY=supportY;
        for(int step=0;step<=steps;++step) {
            const float t=float(step)/float(steps),x=fromX+(toX-fromX)*t,z=fromZ+(toZ-fromZ)*t;
            const auto centre=Query(x,z);
            if(!centre.found||!centre.walkable||std::abs(centre.worldY-previousY)>maximumStep+.0001f) return false;
            for(int ring=0;ring<8;++ring) {
                const float angle=float(ring)*.785398163397f;
                const auto edge=Query(x+radius*std::cos(angle),z+radius*std::sin(angle));
                if(!edge.found||!edge.walkable||std::abs(edge.worldY-centre.worldY)>
                   radius*kMaximumWalkableSlope+.001f) return false;
            }
            previousY=centre.worldY;
        }
        return true;
    }
    std::size_t TriangleCount() const { return triangles_.size(); }
    std::size_t RetainedBytes() const {
        return (nonWalkable_?nonWalkable_->RetainedBytes():0)+(steps_?steps_->RetainedBytes():0)+
            (hingedContact_[0]?hingedContact_[0]->RetainedBytes():0)+
            (hingedContact_[1]?hingedContact_[1]->RetainedBytes():0)+
               triangles_.capacity()*sizeof(Triangle)+normals_.capacity()*sizeof(Point)+
               order_.capacity()*sizeof(std::uint32_t)+nodes_.capacity()*sizeof(Node);
    }
private:
    struct Interval { double begin=0,end=1,height=0,deltaHeight=0;bool walkable=false; };
    using Intervals=std::array<Interval,kMaximumSweepIntervals>;
    struct Node {
        Point minimum{},maximum{};
        // Preorder storage puts a branch's left child immediately after it.
        // A branch stores only its right child; a leaf stores a face range.
        std::uint32_t beginOrRight=0,count=0;
    };
    static_assert(sizeof(Node)==32);
    std::vector<Triangle> triangles_;
    std::shared_ptr<const TriangleSupportSurface> nonWalkable_;
    std::shared_ptr<const TriangleSupportSurface> steps_;
    std::array<std::shared_ptr<const TriangleSupportSurface>,2> hingedContact_;
    std::vector<Point> normals_;
    std::vector<std::uint32_t> order_;
    std::vector<Node> nodes_;
    using Polygon=std::array<Point,6>;
    static bool ValidVolume(float fromX,float fromZ,float toX,float toZ,
                            float minimumY,float maximumY,float radius)
    {
        for(float v:{fromX,fromZ,toX,toZ,minimumY,maximumY,radius})
            if(!std::isfinite(v)||std::abs(v)>1000000.f)return false;
        return minimumY<=maximumY&&radius>0&&radius<=2&&std::hypot(toX-fromX,toZ-fromZ)<=16;
    }
    static std::size_t ClipHeight(const Polygon& input,std::size_t count,
                                  float height,bool keepAbove,Polygon& output)
    {
        if(!count)return 0;
        std::size_t out=0;
        auto previous=input[count-1];
        bool previousInside=keepAbove?previous[1]>=height:previous[1]<=height;
        for(std::size_t i=0;i<count;++i) {
            const auto current=input[i];
            const bool inside=keepAbove?current[1]>=height:current[1]<=height;
            if(inside!=previousInside) {
                const double t=(double(height)-previous[1])/(double(current[1])-previous[1]);
                output[out++]={float(previous[0]+t*(double(current[0])-previous[0])),height,
                               float(previous[2]+t*(double(current[2])-previous[2]))};
            }
            if(inside)output[out++]=current;
            previous=current;previousInside=inside;
        }
        return out;
    }
    static double Cross2(Point a,Point b,Point c)
    {
        return (double(b[0])-a[0])*(double(c[2])-a[2])-
               (double(b[2])-a[2])*(double(c[0])-a[0]);
    }
    static double PointSegmentDistanceSquared(Point p,Point a,Point b)
    {
        const double dx=double(b[0])-a[0],dz=double(b[2])-a[2],length=dx*dx+dz*dz;
        const double t=length>0?std::clamp(((double(p[0])-a[0])*dx+
                            (double(p[2])-a[2])*dz)/length,0.0,1.0):0;
        const double x=double(p[0])-a[0]-t*dx,z=double(p[2])-a[2]-t*dz;
        return x*x+z*z;
    }
    static double SegmentDistanceSquared(Point a,Point b,Point c,Point d)
    {
        const double abC=Cross2(a,b,c),abD=Cross2(a,b,d),cdA=Cross2(c,d,a),cdB=Cross2(c,d,b);
        const bool overlap=std::max(a[0],b[0])>=std::min(c[0],d[0])&&
            std::max(c[0],d[0])>=std::min(a[0],b[0])&&
            std::max(a[2],b[2])>=std::min(c[2],d[2])&&
            std::max(c[2],d[2])>=std::min(a[2],b[2]);
        if(overlap&&((abC<=0&&abD>=0)||(abC>=0&&abD<=0))&&
           ((cdA<=0&&cdB>=0)||(cdA>=0&&cdB<=0)))return 0;
        return std::min({PointSegmentDistanceSquared(a,c,d),PointSegmentDistanceSquared(b,c,d),
                         PointSegmentDistanceSquared(c,a,b),PointSegmentDistanceSquared(d,a,b)});
    }
    static bool ProjectedPolygonContains(const Polygon& polygon,std::size_t count,Point p)
    {
        bool positive=false,negative=false;
        double area=0;
        for(std::size_t i=0;i<count;++i) {
            const auto a=polygon[i],b=polygon[(i+1)%count];
            const auto cross=Cross2(a,b,p);positive|=cross>0;negative|=cross<0;
            area+=double(a[0])*b[2]-double(b[0])*a[2];
        }
        return std::abs(area)>1e-12&&!(positive&&negative);
    }
    static bool SweptFootprintTouches(const Polygon& polygon,std::size_t count,
        Point from,Point to,double radiusSquared)
    {
        if(ProjectedPolygonContains(polygon,count,from)||ProjectedPolygonContains(polygon,count,to))return true;
        for(std::size_t edge=0;edge<count;++edge)
            if(SegmentDistanceSquared(from,to,polygon[edge],polygon[(edge+1)%count])<=radiusSquared)return true;
        return false;
    }
    void StepSupportNode(std::uint32_t index,float x,float z,float toX,float toZ,
                         float minY,float maxY,float radius,Sample& result) const
    {
        const auto& node=nodes_[index];
        if(std::max(x,toX)+radius<node.minimum[0]||std::min(x,toX)-radius>node.maximum[0]||
           std::max(z,toZ)+radius<node.minimum[2]||std::min(z,toZ)-radius>node.maximum[2]||
           maxY<node.minimum[1]||minY>node.maximum[1])return;
        if(!node.count) {
            StepSupportNode(index+1,x,z,toX,toZ,minY,maxY,radius,result);
            StepSupportNode(node.beginOrRight,x,z,toX,toZ,minY,maxY,radius,result);return;
        }
        const Point from{x,0,z},to{toX,0,toZ};
        const double radiusSquared=double(radius)*radius;
        for(auto i=node.beginOrRight;i<node.beginOrRight+node.count;++i) {
            const auto id=order_[i];const auto n=normals_[id];++result.testedTriangles;
            if(n[1]<=1e-7f || std::hypot(n[0],n[2])>kMaximumWalkableSlope*n[1]+1e-7f)continue;
            Polygon a{},b{};const auto& triangle=triangles_[id];
            std::copy(triangle.points.begin(),triangle.points.end(),a.begin());
            const auto first=ClipHeight(a,3,minY,true,b);
            const auto count=ClipHeight(b,first,maxY,false,a);
            if(!count || !SweptFootprintTouches(a,count,from,to,radiusSquared))continue;
            float height=minY;
            for(std::size_t vertex=0;vertex<count;++vertex)height=std::max(height,a[vertex][1]);
            if(result.found && (height<result.worldY || (height==result.worldY && id>result.triangle)))continue;
            result.found=result.walkable=true;result.worldY=height;result.normal=n;
            result.surface=triangle.surface;result.triangle=id;
        }
    }
    bool HorizontalVolumeNodeClear(std::uint32_t index,float x,float z,float toX,float toZ,
                                  float minY,float maxY,float radius,
                                  float ignoredWalkableBelow=-std::numeric_limits<float>::infinity(),
                                  std::array<float,2> floorRise={}) const
    {
        const auto& node=nodes_[index];
        if(std::max(x,toX)+radius<node.minimum[0]||std::min(x,toX)-radius>node.maximum[0]||
           std::max(z,toZ)+radius<node.minimum[2]||std::min(z,toZ)-radius>node.maximum[2]||
           maxY<node.minimum[1]||minY>node.maximum[1])return true;
        if(!node.count)return HorizontalVolumeNodeClear(index+1,x,z,toX,toZ,minY,maxY,radius,ignoredWalkableBelow,floorRise)&&
                               HorizontalVolumeNodeClear(node.beginOrRight,x,z,toX,toZ,minY,maxY,radius,ignoredWalkableBelow,floorRise);
        const Point from{x,0,z},to{toX,0,toZ};
        const double radiusSquared=double(radius)*radius;
        for(auto i=node.beginOrRight;i<node.beginOrRight+node.count;++i) {
            Polygon a{},b{};
            const auto id=order_.empty()?i:order_[i];const auto& triangle=triangles_[id];
            bool walkable=false;
            if(ignoredWalkableBelow!=-std::numeric_limits<float>::infinity()) {
                const auto& n=normals_[id];
                walkable=n[1]>1e-7f && std::hypot(n[0],n[2])<=kMaximumWalkableSlope*n[1]+1e-7f;
            }
            std::copy(triangle.points.begin(),triangle.points.end(),a.begin());
            const auto first=ClipHeight(a,3,walkable?std::max(minY,ignoredWalkableBelow):minY,true,b);
            const auto count=ClipHeight(b,first,maxY,false,a);
            if(!count)continue;
            if(walkable&&(floorRise[0]!=0.f||floorRise[1]!=0.f)) {
                // After clipping the fixed height band, flatten only Y against
                // the sloped lower plane. The footprint test uses X and Z.
                for(std::size_t vertex=0;vertex<count;++vertex) {
                    auto& p=a[vertex];
                    p[1]-=floorRise[0]*(p[0]-x)+floorRise[1]*(p[2]-z);
                }
                const auto aboveSlope=ClipHeight(a,count,minY,true,b);
                if(aboveSlope&&SweptFootprintTouches(b,aboveSlope,from,to,radiusSquared))return false;
            } else if(SweptFootprintTouches(a,count,from,to,radiusSquared))return false;
        }
        return true;
    }
    static std::size_t NodeCount(std::size_t triangles)
    {
        if(triangles<=kLeafTriangleLimit)return 1;
        // Median splits distribute faces evenly at each depth. At the last
        // complete level, each leaf with a ninth face splits just once more.
        const auto leaves=std::bit_floor(triangles/kLeafTriangleLimit);
        return 2*(leaves+std::min(leaves,triangles-kLeafTriangleLimit*leaves))-1;
    }
    bool GatherIntervals(std::uint32_t index,double x,double z,double dx,double dz,
                         Intervals& intervals,std::size_t& count) const
    {
        const auto& node=nodes_[index];
        if(std::max(x,x+dx)<node.minimum[0]||std::min(x,x+dx)>node.maximum[0]||
           std::max(z,z+dz)<node.minimum[2]||std::min(z,z+dz)>node.maximum[2]) return true;
        if(!node.count) return GatherIntervals(index+1,x,z,dx,dz,intervals,count)&&
                               GatherIntervals(node.beginOrRight,x,z,dx,dz,intervals,count);
        for(auto i=node.beginOrRight;i<node.beginOrRight+node.count;++i) {
            const auto id=order_[i];const auto n=normals_[id];
            if(n[1]<=1e-7f) continue;
            const auto& p=triangles_[id].points;const auto a=p[0],b=p[1],c=p[2];
            const double den=(double(b[2])-c[2])*(double(a[0])-c[0])+(double(c[0])-b[0])*(double(a[2])-c[2]);
            const double u=((double(b[2])-c[2])*(x-c[0])+(double(c[0])-b[0])*(z-c[2]))/den;
            const double v=((double(c[2])-a[2])*(x-c[0])+(double(a[0])-c[0])*(z-c[2]))/den;
            const double du=((double(b[2])-c[2])*dx+(double(c[0])-b[0])*dz)/den;
            const double dv=((double(c[2])-a[2])*dx+(double(a[0])-c[0])*dz)/den;
            Interval interval;
            bool intersects=true;
            for(const auto bary:std::array<std::array<double,2>,3>{{{{u,du}},{{v,dv}},{{1-u-v,-du-dv}}}}) {
                if(std::abs(bary[1])<1e-15) {if(bary[0]<-1e-10) intersects=false;}
                else if(bary[1]>0) interval.begin=std::max(interval.begin,-bary[0]/bary[1]);
                else interval.end=std::min(interval.end,-bary[0]/bary[1]);
            }
            if(!intersects||interval.begin>interval.end) continue;
            if(count==intervals.size()) return false;
            interval.walkable=std::hypot(n[0],n[2])<=kMaximumWalkableSlope*n[1]+1e-7f;
            interval.height=u*a[1]+v*b[1]+(1-u-v)*c[1];
            interval.deltaHeight=du*a[1]+dv*b[1]+(-du-dv)*c[1];
            intervals[count++]=interval;
        }
        return true;
    }
    static bool SteepIntervalBuried(const Interval& steep,std::span<const Interval> spans)
    {
        // A bridge or raised walkable deck can mask the terrain only where
        // there is continuous, strictly higher walkable support. Clip the
        // two linear height functions to their common interval before merging
        // coverage so even a thin exposed part of the bank stays impassable.
        constexpr double heightMargin=.00001;
        constexpr double joinTolerance=1e-9;
        double covered=steep.begin;
        for(;;) {
            double next=covered;
            for(const auto& top:spans) {
                if(!top.walkable || top.begin>covered+joinTolerance || top.end<covered) continue;
                const double difference=top.height-steep.height-heightMargin;
                const double slope=top.deltaHeight-steep.deltaHeight;
                double from=std::max(steep.begin,top.begin),to=std::min(steep.end,top.end);
                if(slope>0)from=std::max(from,-difference/slope);
                else if(slope<0)to=std::min(to,-difference/slope);
                else if(difference<0)continue;
                if(from>to || from>covered+joinTolerance || to<covered)continue;
                if(to>=steep.end)return true;
                next=std::max(next,to);
            }
            if(next<=covered)return false;
            covered=next;
        }
    }
    bool ContinuousSupport(float x,float z,float toX,float toZ,float maximumStep) const
    {
        Intervals intervals;std::size_t count=0;
        if(!GatherIntervals(0,x,z,double(toX)-x,double(toZ)-z,intervals,count)||!count) return false;
        std::sort(intervals.begin(),intervals.begin()+count,[](const auto& a,const auto& b){
            return a.begin==b.begin?a.end<b.end:a.begin<b.begin;
        });
        double covered=0;
        for(std::size_t i=0;i<count;++i) {
            if(intervals[i].begin>covered+1e-9 ||
               (!intervals[i].walkable && !SteepIntervalBuried(intervals[i],{intervals.data(),count}))) return false;
            covered=std::max(covered,intervals[i].end);
        }
        if(covered<1-1e-9) return false;
        // Check both sides of every triangle boundary. A short raised sliver
        // must not evade the ordinary height samples either. Crossings of
        // overlapping linear planes are continuous; only endpoints can jump.
        for(std::size_t i=0;i<count;++i) for(double t:{intervals[i].begin,intervals[i].end}) {
            if(t<=0||t>=1) continue;
            double before=-std::numeric_limits<double>::infinity(),after=before;
            for(std::size_t j=0;j<count;++j) {
                const auto& span=intervals[j];const double y=span.height+t*span.deltaHeight;
                if(span.begin<t && span.end>=t-1e-9) before=std::max(before,y);
                if(span.begin<=t+1e-9 && span.end>t) after=std::max(after,y);
            }
            if(!std::isfinite(before)||!std::isfinite(after)||std::abs(after-before)>maximumStep+.0001) return false;
        }
        return true;
    }
    std::uint32_t BuildNode(std::uint32_t begin,std::uint32_t count)
    {
        Node node;node.beginOrRight=begin;node.count=count;
        node.minimum.fill(std::numeric_limits<float>::max());
        node.maximum.fill(std::numeric_limits<float>::lowest());
        for(auto i=begin;i<begin+count;++i) for(const auto& p:triangles_[order_[i]].points)
            for(unsigned k=0;k<3;++k) {node.minimum[k]=std::min(node.minimum[k],p[k]);node.maximum[k]=std::max(node.maximum[k],p[k]);}
        const auto index=static_cast<std::uint32_t>(nodes_.size());nodes_.push_back(node);
        if(count>kLeafTriangleLimit) {
            const unsigned axis=node.maximum[0]-node.minimum[0]>node.maximum[2]-node.minimum[2]?0:2;
            const auto middle=begin+count/2;
            const auto centroid=[&](std::uint32_t triangle) {
                const auto& p=triangles_[triangle].points;
                return double(p[0][axis])+p[1][axis]+p[2][axis];
            };
            std::nth_element(order_.begin()+begin,order_.begin()+middle,order_.begin()+begin+count,
                [&](auto a,auto b){const auto ca=centroid(a),cb=centroid(b);return ca==cb?a<b:ca<cb;});
            BuildNode(begin,middle-begin);
            const auto right=BuildNode(middle,begin+count-middle);
            nodes_[index].count=0;nodes_[index].beginOrRight=right;
        }
        return index;
    }
    void QueryNode(std::uint32_t index,float x,float z,float minY,float maxY,Sample& result) const
    {
        const auto& node=nodes_[index];
        if(x<node.minimum[0]||x>node.maximum[0]||z<node.minimum[2]||z>node.maximum[2]||
           node.maximum[1]<minY||node.minimum[1]>maxY) return;
        if(!node.count) {QueryNode(index+1,x,z,minY,maxY,result);QueryNode(node.beginOrRight,x,z,minY,maxY,result);return;}
        for(auto i=node.beginOrRight;i<node.beginOrRight+node.count;++i) {
            const auto id=order_[i];const auto n=normals_[id];
            ++result.testedTriangles;
            if(n[1]<=1e-7f) continue; // Downward shell/vertical banks cannot be a floor.
            const auto& p=triangles_[id].points;const auto a=p[0],b=p[1],c=p[2];
            const double den=(double(b[2])-c[2])*(double(a[0])-c[0])+(double(c[0])-b[0])*(double(a[2])-c[2]);
            const double u=((double(b[2])-c[2])*(double(x)-c[0])+(double(c[0])-b[0])*(double(z)-c[2]))/den;
            const double v=((double(c[2])-a[2])*(double(x)-c[0])+(double(a[0])-c[0])*(double(z)-c[2]))/den;
            if(std::min({u,v,1-u-v}) < -1e-7) continue;
            const float y=float(u*a[1]+v*b[1]+(1-u-v)*c[1]);
            if(y<minY||y>maxY||(result.found&&(y<result.worldY||(y==result.worldY&&id>result.triangle)))) continue;
            result.found=true;result.worldY=y;result.normal=n;result.triangle=id;
            result.walkable=std::hypot(n[0],n[2])<=kMaximumWalkableSlope*n[1]+1e-7f;
            result.surface=triangles_[id].surface;
        }
    }
};
}
