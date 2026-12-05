#pragma once

#include "src/leeds/leeds_native_world.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Rebuild a dummy's native sector and entry-info links without relocating pools.
// This edits a copy; the original remains untouched on every validation error.
inline bool storylandMoveDtzWorldEntity(const std::vector<uint8_t>& source,bool vcs,bool building,uint32_t poolIndex,
    const std::array<float,3>& target,const StorylandNativeCollisionModel& collision,
    std::vector<uint8_t>& output,std::string& error,bool newlyAllocated=false) {
    output.clear();error.clear();
    const auto fail=[&](const char* reason){error=reason;return false;};
    const auto contains=[&](uint64_t offset,uint64_t length) {
        return offset<=source.size()&&length<=source.size()-offset;
    };
    const auto read=[&](uint64_t offset) {
        uint32_t value=0;if(contains(offset,4))std::memcpy(&value,source.data()+size_t(offset),4);return value;
    };
    const auto real=[&](uint64_t offset) {
        float value=0;if(contains(offset,4))std::memcpy(&value,source.data()+size_t(offset),4);return value;
    };
    if(!contains(0,0x78)||read(8)!=source.size()||!std::all_of(target.begin(),target.end(),
        [](float v){return std::isfinite(v)&&std::fabs(v)<=1000000;}))return fail("Invalid GTAG data or target position.");
    const uint32_t relocOffset=read(0x10),relocCount=read(0x14);
    if(uint64_t(relocOffset)+uint64_t(relocCount)*4!=source.size())
        return fail("Unsupported GTAG relocation table layout.");
    struct Pool {uint32_t header=0,items=0,flags=0,count=0,stride=0;};
    const auto pool=[&](uint32_t field,uint32_t stride,Pool& result) {
        result.header=read(field);result.stride=stride;
        if(!contains(result.header,16)||result.header<0x20)return false;
        result.items=read(result.header);result.flags=read(result.header+4);result.count=read(result.header+8);
        return result.count>0&&result.count<=200000&&contains(result.items,uint64_t(result.count)*stride)&&
            contains(result.flags,result.count);
    };
    Pool dummy,entries,pointers;
    if(!pool(building?0x24:0x2c,96,dummy)||!pool(0x30,20,entries)||!pool(0x34,12,pointers)||
        poolIndex>=dummy.count||(source[dummy.flags+poolIndex]&0x80))return fail("Invalid dummy or node pools.");
    const uint32_t row=dummy.items+poolIndex*96,sectors=read(0x4c);
    const uint32_t side=vcs?50u:100u, stride=vcs?56u:44u;
    const uint32_t mainList=building?0u:(vcs?12u:9u), overlapList=mainList+1u;
    const uint32_t entryOffset=vcs?0x44u:0x4cu;
    if(!contains(sectors,uint64_t(side)*side*stride))return fail("Native sector table is incomplete.");
    std::array<float,16> matrix{};
    for(unsigned column=0;column<4;++column)for(unsigned axis=0;axis<3;++axis) {
        matrix[column*4+axis]=real(row+column*16+axis*4);
        if(!std::isfinite(matrix[column*4+axis]))return fail("Dummy transform is invalid.");
    }
    matrix[15]=1;
    using Sector=std::pair<uint32_t,uint32_t>;
    const auto cells=[&](const std::array<float,3>& position,std::set<Sector>& result) {
        result.clear();
        const auto& lo=collision.minimum;const auto& hi=collision.maximum;
        const std::array<StorylandNativePoint,4> corners{{lo,hi,{hi.x,lo.y,lo.z},{lo.x,hi.y,hi.z}}};
        float minX=std::numeric_limits<float>::infinity(),minY=minX,maxX=-minX,maxY=-minX;
        for(const auto& corner:corners) {
            const float x=position[0]+matrix[0]*corner.x+matrix[4]*corner.y+matrix[8]*corner.z;
            const float y=position[1]+matrix[1]*corner.x+matrix[5]*corner.y+matrix[9]*corner.z;
            if(!std::isfinite(x)||!std::isfinite(y))return false;
            minX=std::min(minX,x);maxX=std::max(maxX,x);minY=std::min(minY,y);maxY=std::max(maxY,y);
        }
        const float worldMinX=vcs?-2400.0f:-2000.0f, worldMinY=-2000.0f;
        const float cellSize=vcs?80.0f:40.0f;
        const auto sx=[&](float x){return int((x-worldMinX)/cellSize);};
        const auto sy=[&](float y){return int((y-worldMinY)/cellSize);};
        const int x0=sx(minX),x1=sx(maxX),y0=sy(minY),y1=sy(maxY);
        const int midX=sx((minX+maxX)*.5f),midY=sy((minY+maxY)*.5f);
        if(minX<worldMinX||maxX>=worldMinX+side*cellSize||minY<worldMinY||maxY>=worldMinY+side*cellSize||
            x0<0||x1>=int(side)||y0<0||y1>=int(side))return false;
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x)
            result.emplace(uint32_t(y*side+x),x==midX&&y==midY?mainList:overlapList);
        return true;
    };
    std::set<Sector> expectedOld,expectedNew;
    if(!cells({matrix[12],matrix[13],matrix[14]},expectedOld)||!cells(target,expectedNew))
        return fail("Dummy bounds fall outside the native world sector grid.");
    std::vector<uint32_t> relocations;relocations.reserve(size_t(relocCount)+64);
    std::set<uint32_t> relocationSet;
    for(uint32_t i=0;i<relocCount;++i) {
        const uint32_t field=read(uint64_t(relocOffset)+uint64_t(i)*4);
        if(field%4||!contains(field,4)||field>=relocOffset||read(field)==0||!relocationSet.insert(field).second)
            return fail("Invalid or duplicate GTAG relocation entry.");
        relocations.push_back(field);
    }
    const auto inPool=[&](uint32_t address,const Pool& p) {
        return address>=p.items&&uint64_t(address)<uint64_t(p.items)+uint64_t(p.count)*p.stride&&
            (address-p.items)%p.stride==0&&!(source[p.flags+(address-p.items)/p.stride]&0x80);
    };
    struct OldLink {uint32_t entry,node,head,sector;};
    std::vector<OldLink> oldLinks;
    std::set<Sector> actualOld;
    uint32_t previous=0;
    if(building) {
        // Buildings have no entry-info chain. Walk both building lists,
        // checking the full pointer chain and locating this exact entity.
        std::set<uint32_t> visited;
        for(uint32_t cell=0;cell<side*side;++cell)for(uint32_t list=0;list<=1;++list) {
            const uint32_t sector=sectors+cell*stride,head=sector+list*4;
            uint32_t prior=0;
            for(uint32_t node=read(head);node;node=read(node+8)) {
                if(!inPool(node,pointers)||!visited.insert(node).second||read(node+4)!=prior)
                    return fail("Building sector pointer chain is inconsistent.");
                if(read(node)==row) {
                    if(!actualOld.emplace(cell,list).second)return fail("Duplicate building sector membership.");
                    oldLinks.push_back({0,node,head,sector});
                }
                prior=node;
            }
        }
    } else for(uint32_t entry=read(row+entryOffset);entry;) {
        if(!inPool(entry,entries)||oldLinks.size()>=entries.count||read(entry+12)!=previous)
            return fail("Invalid dummy entry-info chain.");
        const uint32_t head=read(entry),node=read(entry+4),sector=read(entry+8);
        if(!inPool(node,pointers)||read(node)!=row||sector<sectors||
            (sector-sectors)%stride||uint64_t(sector)>=uint64_t(sectors)+uint64_t(side)*side*stride||
            head<sector||head>=sector+stride||(head-sector)%4)
            return fail("Dummy sector link references invalid native data.");
        const uint32_t list=(head-sector)/4,cell=(sector-sectors)/stride;
        if((list!=mainList&&list!=overlapList)||!actualOld.emplace(cell,list).second)
            return fail("Dummy has unexpected or duplicate sector membership.");
        const uint32_t prior=read(node+4),next=read(node+8);
        if((prior&&(!inPool(prior,pointers)||read(prior+8)!=node))||(!prior&&read(head)!=node)||
            (next&&(!inPool(next,pointers)||read(next+4)!=node)))
            return fail("Dummy PtrNode chain is inconsistent.");
        oldLinks.push_back({entry,node,head,sector});previous=entry;entry=read(entry+16);
    }
    if(newlyAllocated) {
        if(!actualOld.empty()||(!building&&read(row+entryOffset)!=0))return fail("New entity already has native sector links.");
    } else if(actualOld!=expectedOld||actualOld.empty())
        return fail("Dummy links do not match native collision bounds.");
    for(const auto& cell:expectedNew) {
        const uint32_t head=read(sectors+cell.first*stride+cell.second*4);
        if(head&&(!inPool(head,pointers)||read(head+4)!=0))
            return fail("Destination sector has an invalid PtrNode head.");
    }
    const auto freeCount=[&](const Pool& p) {
        size_t count=0;for(uint32_t i=0;i<p.count;++i)if(source[p.flags+i]&0x80)++count;return count;
    };
    if((!building&&expectedNew.size()>freeCount(entries)+oldLinks.size())||expectedNew.size()>freeCount(pointers)+oldLinks.size())
        return fail("Not enough free native sector-link nodes.");
    std::vector<uint8_t> edited=source;
    const auto get=[&](uint32_t at){uint32_t v=0;std::memcpy(&v,edited.data()+at,4);return v;};
    const auto put=[&](uint32_t at,uint32_t v){std::memcpy(edited.data()+at,&v,4);};
    const auto pointer=[&](uint32_t at,uint32_t value) {
        put(at,value);
        if(value)relocationSet.insert(at);else relocationSet.erase(at);
    };
    for(const auto& link:oldLinks) {
        const uint32_t prior=get(link.node+4),next=get(link.node+8);
        if(prior)pointer(prior+8,next);else pointer(link.head,next);
        if(next)pointer(next+4,prior);
        for(unsigned offset=0;offset<12;offset+=4)pointer(link.node+offset,0);
        if(!building) {
            for(unsigned offset=0;offset<20;offset+=4)pointer(link.entry+offset,0);
            edited[entries.flags+(link.entry-entries.items)/20]|=0x80;
        }
        edited[pointers.flags+(link.node-pointers.items)/12]|=0x80;
    }
    if(!building)pointer(row+entryOffset,0);
    const auto allocate=[&](const Pool& p)->uint32_t {
        uint32_t current=get(p.header+12);
        for(uint32_t attempt=0;attempt<p.count;++attempt) {
            current=current>=p.count-1?0:current+1;
            auto& flag=edited[p.flags+current];
            if(flag&0x80) {
                flag=uint8_t((uint32_t(flag)+1u)&0x7fu);put(p.header+12,current);
                return p.items+current*p.stride;
            }
        }
        return 0;
    };
    for(const auto& item:expectedNew) {
        const uint32_t node=allocate(pointers),entry=building?0:allocate(entries);
        if(!node||(!building&&!entry))return fail("Native sector-node allocation failed.");
        const uint32_t sector=sectors+item.first*stride,head=sector+item.second*4;
        const uint32_t oldHead=get(head),oldEntry=building?0:get(row+entryOffset);
        pointer(node,row);pointer(node+4,0);pointer(node+8,oldHead);
        if(oldHead)pointer(oldHead+4,node);
        pointer(head,node);
        if(!building) {
            pointer(entry,head);pointer(entry+4,node);pointer(entry+8,sector);
            pointer(entry+12,0);pointer(entry+16,oldEntry);
            if(oldEntry)pointer(oldEntry+12,entry);
            pointer(row+entryOffset,entry);
        }
    }
    for(unsigned axis=0;axis<3;++axis)std::memcpy(edited.data()+row+48+axis*4,&target[axis],4);
    std::vector<uint32_t> rebuilt;rebuilt.reserve(relocationSet.size());
    for(uint32_t at:relocations)if(relocationSet.erase(at))rebuilt.push_back(at);
    rebuilt.insert(rebuilt.end(),relocationSet.begin(),relocationSet.end());
    if(rebuilt.size()>UINT32_MAX||uint64_t(relocOffset)+rebuilt.size()*4ull>UINT32_MAX)
        return fail("GTAG relocation table would overflow.");
    edited.resize(size_t(relocOffset)+rebuilt.size()*4);
    for(size_t i=0;i<rebuilt.size();++i)std::memcpy(edited.data()+relocOffset+i*4,&rebuilt[i],4);
    put(8,uint32_t(edited.size()));put(0x14,uint32_t(rebuilt.size()));
    output=std::move(edited);return true;
}

inline bool storylandMoveDtzDummy(const std::vector<uint8_t>& source,bool vcs,uint32_t poolIndex,
    const std::array<float,3>& target,const StorylandNativeCollisionModel& collision,
    std::vector<uint8_t>& output,std::string& error,bool newlyAllocated=false) {
    return storylandMoveDtzWorldEntity(source,vcs,false,poolIndex,target,collision,output,error,newlyAllocated);
}
inline bool storylandMoveDtzBuilding(const std::vector<uint8_t>& source,bool vcs,uint32_t poolIndex,
    const std::array<float,3>& target,const StorylandNativeCollisionModel& collision,
    std::vector<uint8_t>& output,std::string& error,bool newlyAllocated=false) {
    return storylandMoveDtzWorldEntity(source,vcs,true,poolIndex,target,collision,output,error,newlyAllocated);
}

inline bool storylandMoveVcsDtzDummy(const std::vector<uint8_t>& source,uint32_t poolIndex,
    const std::array<float,3>& target,const StorylandNativeCollisionModel& collision,
    std::vector<uint8_t>& output,std::string& error,bool newlyAllocated=false) {
    return storylandMoveDtzDummy(source,true,poolIndex,target,collision,output,error,newlyAllocated);
}
