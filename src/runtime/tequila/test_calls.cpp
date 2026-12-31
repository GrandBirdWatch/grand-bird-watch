// Link only the in-process controller test types. No game or VISE runtime.
#define KF_TEST
#undef NDEBUG
#include <cassert>
#include <string>
#include <vector>
#include "../GrandBirdWatch.cpp"

using namespace kf;
static std::vector<std::string> events;
static bool fail;
static U announces;
static vise_status_t VISE_CALL emit(void*,vise_str_view_t name,vise_str_view_t data,U flags) {
    assert(std::string_view(name.data,name.len)=="gbw:bird_calls_7" && !flags);
    assert(data.data && data.len==std::strlen(data.data));
    if(fail) return VISE_ERR_UNAVAILABLE;
    events.emplace_back(data.data,data.len);
    return VISE_OK;
}
static void VISE_CALL logTest(void*,vise_log_level_t,vise_str_view_t line) {
    if(std::string_view(line.data,line.len)=="Kingfisher: Bird ID voice source ready gbw:bird_calls_7") ++announces;
}
int main() {
    // The three original GBWCalls7 records captured by src/phone/test_calls.cpp.
    const std::string golden=
        "\"303030303030303030303030303030321ec300000000000000000000030000000000000000000000"
        "303030303030303030303030303030330400000001000000ecc20000000000000000000001000000"
        "00000000000000000000000000000000000010430000fac300002041000000000100000024c20000\"";
    const std::string zeros(80,'0');
    vise_host_api_v1 host{};
    host.log=logTest;game::host=&host;
    Controller c{};
    auto& sender=birdCallEvents;
    auto tick=[&](U tick) {sender.tick(c,tick,&host);};
    sender.tick(c,41,nullptr);
    tick(42);host.emit_event=emit;tick(43);
    host.size=sizeof(host);
    fail=true;tick(44);
    assert(!sender.connected && events.empty() && !announces);
    fail=false;tick(45);
    assert(events.size()==1 && events.back()=="true" && announces==1);
    tick(1000);assert(events.size()==1);
    tick(1045);assert(events.size()==2 && events.back()=="true");
    sender.wall=U(GetTickCount64())-1001;
    tick(1045);assert(events.size()==3 && events.back()=="true");
    for(U cycle=0;cycle<3;++cycle) {
        events.clear();
        auto& w=c.whistle;auto& b=c.thrush;auto& n=c.song;
        std::memcpy(&w.caller,"0000000000000002",16);
        w.started=49950;w.notes=3;w.voice=Voice::Call;w.interval=0xabcdef;w.count=47;
        std::memcpy(&b.source,"0000000000000003",16);
        b.since=49900;b.voice=Voice::Alarm;b.playing=true;b.take=1;b.test=true;b.lastDemo=11;
        n.at={144,-500,10,99};n.source={};n.playing=true;n.since=49700;n.test=true;n.count=79;
        const U start=cycle==1?~0u-40:50000;
        tick(start);
        assert(events.size()==1 && events.back()==golden && announces==cycle+1);
        tick(start+79);assert(events.size()==1);
        tick(start+80);assert(events.size()==2 && events.back()==golden);
        w.stop();tick(start+160);
        assert(events.back()=="\""+zeros+golden.substr(81));
        b.stop();tick(start+240);
        assert(events.back()=="\""+zeros+zeros+golden.substr(161));
        n.source={1,0x0123456789abcdefull};tick(start+320);
        assert(events.back().substr(161,32)=="0100000000000000efcdab8967452301");
        n.stop();fail=true;tick(start+321);assert(events.size()==5);
        fail=false;tick(start+322);assert(events.size()==6 && events.back()=="true");
        b.source={};b.playing=true;tick(start+323);
        assert(events.back()=="\""+zeros+std::string(32,'0')+golden.substr(113,48)+zeros+"\"");
        b.stop();tick(start+324);
        assert(events.back()=="true" && std::count(events.begin(),events.end(),"false")==0);
        sender.shutdown(&host);sender.shutdown(&host);
        assert(events.back()=="false" && std::count(events.begin(),events.end(),"false")==1);
    }
    std::puts("PASS real controller types, exact event.hex, simultaneous voices, isolated playback,"
              " full handles, preview, pause, wrap, retry, end-of-call heartbeat, restart and shutdown");
}
