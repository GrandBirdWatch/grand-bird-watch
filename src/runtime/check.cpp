#include "stream_index.hpp"
#include <map>
#include <set>
#include <iostream>
struct Sample {float x,y,z,fx,fy,fz,rx,ry,rz;};
struct Motion {unsigned dict,clip,ms;};
#include "flight.inc"
#include "nightjar.inc"
#include "blackbird.inc"
#include "nightheron.inc"
static_assert(daySleep.ms==4000 && nightCall.ms==5100 && daySleep.dict!=nightCall.dict);
struct Bird {const char *name,*zh,*action; float scale; uint64_t id; unsigned key,discovery; Motion display;};
constexpr Bird birds[]{
#include "species.inc"
};
static unsigned dictionaryKey(const std::string& stem) {
    unsigned h=0;
    for(unsigned char c:stem) {h+=c;h+=h<<10;h^=h>>6;}
    h+=h<<3;h^=h>>11;
    return h+(h<<15);
}
int main(int argc,char**argv) {
    using namespace vise_vfs;
    if(argc!=2) return 2;
    StreamIndex index;
    namespace fs=std::filesystem;
    const auto stream=fs::absolute(fs::path(argv[1])/"stream").lexically_normal();
    auto s=index.scan(stream);
    const auto root=stream/"Kingfisher", layer=root/"06-lod"/"addon", face=root/"05-face08"/"addon";
    std::map<std::string,fs::path> layers;
    const bool fullSet=fs::exists(layer), faceSet=fs::exists(face);
    if(fullSet || faceSet || s.skipped_stem_collisions) {
        // The facial overlays sort before the first repair layer. Verify
        // every previous version too, including an older resident handle.
        unsigned collisions=0;
        for(auto bird:{"blackbird","kingfisher","nightheron","nightjar"})
            for(auto part:{"body","teeth","feather"}) for(auto lod:{"","+lo"}) {
                const auto name=std::string("crb_")+bird+"_m_00_"+part+"_00"+lod+".zdd";
                auto known=[&](fs::path dir) {
                    return fs::is_regular_file(dir/name) && !fs::is_symlink(dir/name);
                };
                if(!known(root/"addon")) return 3;
                if(fullSet) {
                    if(!known(layer)) return 3;
                    layers[name]=layer/name;
                    ++collisions;
                }
                if(faceSet && std::string_view(part)=="teeth" && std::string_view(bird)!="kingfisher") {
                    if(!known(face)) return 3;
                    layers[name]=face/name;
                    ++collisions;
                }
            }
        if(s.skipped_stem_collisions!=collisions || s.hit_file_limit) return 3;
    }
    std::set<std::string> required{"gbw_kingfisher_prey.zdr","gbw_kingfisher_prey.ztyp",
        "gbw_blackbird_worm.zdr","gbw_blackbird_worm.ztyp"};
    std::map<unsigned,Motion> expected;
    for(Motion m:{hunt,carry,eat,daySleep,nightCall,heronIdle,wormPull}) expected.emplace(m.dict,m);
    for(const auto& bird:birds) expected.emplace(bird.display.dict,bird.display);
    for(const auto& take:walkTakes) expected.emplace(take.clip.dict,take.clip);
    for(Motion m:songClips) expected.emplace(m.dict,m);
    if(expected.size()!=9+std::size(walkTakes)+std::size(songClips)) return 3;
    for(auto &e:index.snapshot_entries()) {
        if(auto found=layers.find(e.stem+".zdd");e.ext=="zdd" && found!=layers.end()) {
            if(fs::path(std::u8string(e.local_utf8_path.begin(),e.local_utf8_path.end())).lexically_normal()!=found->second ||
               !is_early_addon_path(e.local_utf8_path) || preflight_stream_file(e.local_utf8_path,e.ext))
                return 3;
            layers.erase(found);
            continue;
        }
        const auto key=dictionaryKey(e.stem);
        if(e.ext=="zcd"?!expected.contains(key):!required.erase(e.stem+"."+e.ext)) continue;
        if(!is_early_addon_path(e.local_utf8_path)) return 4;
        if(auto problem=preflight_stream_file(e.local_utf8_path,e.ext)) {
            std::cerr<<problem<<"\n";return 5;
        }
        if(e.ext=="zcd") {
            std::vector<uint8_t> sys;
            const char* why=nullptr;
            if(!load_zcd_system_image(e.local_utf8_path,sys,why)) return 6;
            auto anim=parse_zcd_system_image(sys.data(),sys.size(),"",0);
            const auto m=expected.at(key);
            expected.erase(key);
            if(!anim.ok || anim.dict_hash!=m.dict || anim.clips.size()!=1 ||
               anim.clips[0].hash32!=m.clip || std::abs(anim.clips[0].duration-m.ms/1000.f)>.001f) return 7;
        }
    }
    if(!layers.empty()) return 3;
    if(s.skipped_stem_collisions) std::cout<<"PASS VISE selects all expected LOD files, "<<s.skipped_stem_collisions<<" preserved copies\n";
    if(!required.empty() || !expected.empty()) return 8;
    std::cout<<"PASS VISE stream preflight: tiger shark, hunt, landing, meal, three displays, sleep, night call, heron idle, walk, worm and pull\n";
}
