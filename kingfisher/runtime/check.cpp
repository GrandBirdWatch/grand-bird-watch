#include "stream_index.hpp"
#include <set>
#include <iostream>
struct Sample {float x,y,z,fx,fy,fz,rx,ry,rz;};
struct Motion {unsigned dict,clip,ms;};
#include "flight.inc"
int main(int argc,char**argv) {
    using namespace vise_vfs;
    if(argc!=2) return 2;
    StreamIndex index;
    auto s=index.scan(std::filesystem::path(argv[1])/"stream");
    if(s.skipped_stem_collisions) return 3;
    std::set<std::string> required{"wildlife@kingfisher_v2_water.zcd","wildlife@kingfisher_v2_return.zcd",
        "wildlife@kingfisher_v2_tiger_feed.zcd","gbw_kingfisher_prey.zdr","gbw_kingfisher_prey.ztyp"};
    for(auto &e:index.snapshot_entries()) {
        if(!required.erase(e.stem+"."+e.ext)) continue;
        if(!is_early_addon_path(e.local_utf8_path)) return 4;
        if(auto problem=preflight_stream_file(e.local_utf8_path,e.ext)) {
            std::cerr<<problem<<"\n";return 5;
        }
        if(e.ext=="zcd") {
            std::vector<uint8_t> sys;
            const char* why=nullptr;
            if(!load_zcd_system_image(e.local_utf8_path,sys,why)) return 6;
            auto anim=parse_zcd_system_image(sys.data(),sys.size(),"",0);
            auto m=e.stem=="wildlife@kingfisher_v2_return"?carry:e.stem=="wildlife@kingfisher_v2_tiger_feed"?eat:hunt;
            if(!anim.ok || anim.dict_hash!=m.dict || anim.clips.size()!=1 ||
               anim.clips[0].hash32!=m.clip || std::abs(anim.clips[0].duration-m.ms/1000.f)>.001f) return 7;
        }
    }
    if(!required.empty()) return 8;
    std::cout<<"PASS VISE stream preflight: tiger shark, hunt, landing, meal and rest\n";
}
