#pragma once
#include "src/ps2/storyland_ps2_disc.h"
#include <chrono>
#include <fstream>
#include <map>
#include <set>

// ISO 9660 level-2 writer for an extracted PS2 disc. Inputs are read-only.
inline bool storylandPs2BuildIso(const std::filesystem::path& rootPath,const std::filesystem::path& outputPath,std::string& error) {
    namespace fs=std::filesystem;
    struct Item {fs::path source;std::string name;std::size_t parent=0;bool directory=false;std::uint32_t size=0,sector=0;std::vector<std::size_t> children;std::string generated;};
    std::error_code ec;const fs::path root=fs::weakly_canonical(rootPath,ec);
    if(ec||!fs::is_directory(root,ec)){error="Select an extracted game directory.";return false;}
    const fs::path output=fs::absolute(outputPath,ec).lexically_normal();
    if(ec||fs::exists(output,ec)){error="Choose a new output filename; existing files are not overwritten.";return false;}
    const auto outputParent=fs::weakly_canonical(output.parent_path(),ec);
    if(ec||!fs::is_directory(outputParent,ec)){error="Output folder does not exist.";return false;}
    auto rel=outputParent.lexically_relative(root);
    if(!rel.empty() && *rel.begin()!=".."){error="Save the ISO outside the game directory.";return false;}
    std::vector<Item> items(1);items[0].source=root;items[0].directory=true;
    std::vector<std::string> bootCandidates;
    auto makeName=[](std::string name,bool directory,std::string& result)->bool {
        if(name.empty()||name.size()>(directory?31u:29u))return false;
        for(char& c:name){unsigned char u=static_cast<unsigned char>(c);if(u>127)return false;c=char(std::toupper(u));if(!(std::isalnum(static_cast<unsigned char>(c))||c=='_'||c=='.'))return false;}
        if(name=="."||name==".."||name.front()=='.'||name.back()=='.')return false;
        result=name+(directory?"":";1");return true;
    };
    for(std::size_t index=0;index<items.size();++index) {
        if(!items[index].directory)continue;
        if(items.size()>65535){error="Too many ISO entries.";return false;}
        std::vector<fs::directory_entry> entries;
        fs::directory_iterator iter(items[index].source,fs::directory_options::none,ec),end;
        if(ec){error="Cannot read game directory: "+ec.message();return false;}
        for(;iter!=end;iter.increment(ec)){if(ec){error="Cannot enumerate game directory.";return false;}entries.push_back(*iter);}
        std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.path().filename().u8string()<b.path().filename().u8string();});
        std::set<std::string> unique;
        for(const auto& entry:entries){
            auto st=entry.symlink_status(ec);if(ec||fs::is_symlink(st)){error="Symlinks or unreadable entries are not supported in ISO source.";return false;}
            const bool dir=fs::is_directory(st);if(!dir&&!fs::is_regular_file(st)){error="Unsupported source entry.";return false;}
            std::string isoName;if(!makeName(entry.path().filename().u8string(),dir,isoName)||!unique.insert(isoName).second){error="Unsupported or duplicate ISO name: "+entry.path().filename().u8string();return false;}
            Item child;child.source=entry.path();child.name=isoName;child.directory=dir;child.parent=index;
            if(!dir){auto size=entry.file_size(ec);if(ec||size>0xffffffffull){error="A source file is unreadable or exceeds 4 GiB.";return false;}child.size=std::uint32_t(size);}
            if(index==0&&!dir && (isoName.rfind("SLUS_",0)==0||isoName.rfind("SLES_",0)==0||isoName.rfind("SCUS_",0)==0||isoName.rfind("SCES_",0)==0)) {
                bootCandidates.push_back(isoName);
            }
            items[index].children.push_back(items.size());items.push_back(std::move(child));
        }
    }
    bool hasConfig=false;for(auto child:items[0].children)if(items[child].name=="SYSTEM.CNF;1")hasConfig=true;
    if(!hasConfig){if(bootCandidates.size()!=1){error=bootCandidates.empty()?"No SYSTEM.CNF or PS2 executable found in game root.":"Multiple PS2 executables found; provide SYSTEM.CNF.";return false;}Item cnf;cnf.parent=0;cnf.name="SYSTEM.CNF;1";cnf.generated="BOOT2 = cdrom0:\\"+bootCandidates.front()+"\r\nVER = 1.00\r\n";cnf.size=std::uint32_t(cnf.generated.size());items[0].children.push_back(items.size());items.push_back(std::move(cnf));}
    for(auto& item:items)if(item.directory)std::sort(item.children.begin(),item.children.end(),
        [&](std::size_t a,std::size_t b){return items[a].name<items[b].name;});
    std::vector<std::size_t> dirs;for(std::size_t i=0;i<items.size();++i)if(items[i].directory)dirs.push_back(i);
    if(dirs.size()>65535){error="Too many directories.";return false;}
    std::map<std::size_t,std::uint16_t> dirId;for(std::size_t i=0;i<dirs.size();++i)dirId[dirs[i]]=std::uint16_t(i+1);
    auto recSize=[](std::size_t n){return std::size_t(33+n+(n%2==0));};
    auto dirSize=[&](const Item& dir){std::size_t size=0;auto add=[&](std::size_t n){if(size%2048+n>2048)size=(size+2047)&~std::size_t(2047);size+=n;};add(recSize(1));add(recSize(1));for(auto c:dir.children)add(recSize(items[c].name.size()));return (size+2047)&~std::size_t(2047);};
    std::size_t pathSize=0;for(auto i:dirs){auto n=i==0?1:items[i].name.size();pathSize+=8+n+(n%2);}
    if(pathSize>0xffffffffu){error="ISO path table is too large.";return false;}
    const std::uint32_t lPath=18,pathSectors=std::uint32_t((pathSize+2047)/2048),mPath=lPath+pathSectors;
    std::uint64_t next=std::uint64_t(mPath)+pathSectors;
    for(auto i:dirs){const auto size=dirSize(items[i]);if(size>0xffffffffu||next>0xffffffffu){error="ISO directory limit exceeded.";return false;}items[i].sector=std::uint32_t(next);items[i].size=std::uint32_t(size);next+=size/2048;}
    for(auto& item:items)if(!item.directory){if(next>0xffffffffu){error="ISO sector limit exceeded.";return false;}item.sector=std::uint32_t(next);next+=(std::uint64_t(item.size)+2047)/2048;}
    if(next>0xffffffffu){error="ISO sector limit exceeded.";return false;}
    auto put16=[](std::uint8_t* p,std::uint16_t x){p[0]=x;p[1]=x>>8;p[2]=x>>8;p[3]=x;};
    auto put32=[](std::uint8_t* p,std::uint32_t x){for(int i=0;i<4;++i){p[i]=std::uint8_t(x>>(8*i));p[4+i]=std::uint8_t(x>>(8*(3-i)));}};
    auto putle=[](std::uint8_t* p,std::uint32_t x){for(int i=0;i<4;++i)p[i]=std::uint8_t(x>>(8*i));};
    auto putbe=[](std::uint8_t* p,std::uint32_t x){for(int i=0;i<4;++i)p[i]=std::uint8_t(x>>(8*(3-i)));};
    auto writeRecord=[&](std::vector<std::uint8_t>& data,std::size_t& off,const Item& item,const std::string& name){const auto n=recSize(name.size());if(off%2048+n>2048)off=(off+2047)&~std::size_t(2047);auto* p=data.data()+off;p[0]=std::uint8_t(n);put32(p+2,item.sector);put32(p+10,item.size);p[18]=126;p[19]=1;p[20]=1;p[25]=item.directory?2:0;put16(p+28,1);p[32]=std::uint8_t(name.size());std::copy(name.begin(),name.end(),p+33);off+=n;};
    const auto token=std::chrono::steady_clock::now().time_since_epoch().count();const fs::path temporary=outputParent/(output.filename().u8string()+".tmp-"+std::to_string(token));
    std::ofstream out(temporary,std::ios::binary|std::ios::out);if(!out){error="Cannot create temporary ISO.";return false;}
    auto fail=[&](const std::string& message){out.close();fs::remove(temporary,ec);error=message;return false;};
    std::vector<std::uint8_t> area(std::size_t(lPath)*2048);auto* p=area.data()+16*2048;p[0]=1;std::copy_n("CD001",5,p+1);p[6]=1;std::fill(p+8,p+72,' ');std::copy_n("STORYLAND",9,p+40);put32(p+80,std::uint32_t(next));put16(p+120,1);put16(p+124,1);put16(p+128,2048);put32(p+132,std::uint32_t(pathSize));putle(p+140,lPath);putbe(p+148,mPath);std::size_t rootAt=156;std::vector<std::uint8_t> rootEntry(2048);std::size_t tmp=0;writeRecord(rootEntry,tmp,items[0],std::string(1,'\0'));std::copy_n(rootEntry.begin(),34,p+rootAt);p[881]=1;
    p=area.data()+17*2048;p[0]=255;std::copy_n("CD001",5,p+1);p[6]=1;out.write(reinterpret_cast<const char*>(area.data()),area.size());
    for(int endian=0;endian<2;++endian){std::vector<std::uint8_t> table(std::size_t(pathSectors)*2048);std::size_t off=0;for(auto index:dirs){const std::string name=index==0?std::string(1,'\0'):items[index].name;auto* q=table.data()+off;q[0]=std::uint8_t(name.size());if(!endian)putle(q+2,items[index].sector);else putbe(q+2,items[index].sector);const auto parent=index==0?1:dirId[items[index].parent];if(!endian){q[6]=parent;q[7]=parent>>8;}else{q[6]=parent>>8;q[7]=parent;}std::copy(name.begin(),name.end(),q+8);off+=8+name.size()+(name.size()%2);}out.write(reinterpret_cast<const char*>(table.data()),table.size());}
    for(auto index:dirs){std::vector<std::uint8_t> directory(items[index].size);std::size_t off=0;writeRecord(directory,off,items[index],std::string(1,'\0'));writeRecord(directory,off,items[index==0?0:items[index].parent],std::string(1,'\1'));for(auto child:items[index].children)writeRecord(directory,off,items[child],items[child].name);out.write(reinterpret_cast<const char*>(directory.data()),directory.size());}
    std::vector<char> buffer(1024*1024);std::vector<char> zeros(2048,0);
    for(const auto& item:items)if(!item.directory){if(!item.generated.empty())out.write(item.generated.data(),item.generated.size());else {std::ifstream in(item.source,std::ios::binary);if(!in)return fail("Cannot read source file: "+item.source.u8string());std::uint64_t remaining=item.size;while(remaining){auto count=std::streamsize(std::min<std::uint64_t>(remaining,buffer.size()));if(!in.read(buffer.data(),count))return fail("Source file changed or became unreadable.");out.write(buffer.data(),count);remaining-=std::uint64_t(count);}if(in.peek()!=std::char_traits<char>::eof())return fail("Source file changed while building.");}auto padding=(2048-item.size%2048)%2048;if(padding)out.write(zeros.data(),padding);if(!out)return fail("Could not write ISO output.");}
    out.flush();if(!out)return fail("Could not finish ISO output.");out.close();
    StorylandPs2Disc verify;std::vector<std::uint8_t> executable;std::string path;
    if(!verify.open(temporary,error)||!verify.bootExecutable(executable,path,error)){fs::remove(temporary,ec);return false;}
    if(fs::exists(output,ec)){fs::remove(temporary,ec);error="Output appeared while building; it was not overwritten.";return false;}
    fs::rename(temporary,output,ec);if(ec){fs::remove(temporary,ec);error="Could not install the ISO output.";return false;}error.clear();return true;
}
