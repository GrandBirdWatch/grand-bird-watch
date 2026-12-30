// Members of Controller. One movable voice for all blackbirds, independent
// of the long-range nightjar. A manual preview always gets priority.
struct BlackbirdSound {
    Entity source{};
    Voice voice=Voice::Blackbird;
    bool playing{},test{};
    U since{},count{},lastDemo{},take{};
    void stop() {
#ifndef KF_TEST
        if(playing) blackbirdAudio.stop();
#endif
        playing=false;source={};test=false;
    }
    static CallMix mix(V point) {
        return mixBlackbird(point,invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_COORD),
                            invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_ROT,2).z);
    }
    bool start(Entity e,V at,U now,Voice kind,U index,bool demo=false) {
        if(index>=(kind==Voice::Alarm?std::size(alarmTakes):std::size(songTakes))) return false;
        if(!Whistle::audible() || (playing && !demo &&
           (test || kind!=Voice::Alarm || voice==Voice::Alarm))) return false;
        const auto level=mix(at);
        if(level.left+level.right<=0) return false;
        stop();
#ifndef KF_TEST
        if(!blackbirdAudio.play(level,kind,3,index)) {status("Blackbird audio unavailable");return false;}
#endif
        voice=kind;source=e;playing=true;test=demo;since=now;take=index;++count;
        char line[96];
        std::snprintf(line,sizeof line,"Blackbird %s %s %u ms",kind==Voice::Alarm?"alarm":"song",
                      recording(kind,3,take).name,duration(kind,3,take));
        status(line);
        return true;
    }
} thrush;
bool playAlarm(Entity e,V at,U now,bool demo) {
    auto next=alarms;
    if(!thrush.start(e,at,now,Voice::Alarm,next.draw(dice),demo)) return false;
    alarms=next;
    return true;
}
void updateBlackbirdSound(U now,bool active,U cmd) {
    const bool demo=preview.kind==2 && preview.state==Preview::Playing &&
                    songIndex(preview.clip)!=~0u;
    if(active && selected==2 && (cmd&AlarmPreview)) {
        feedback=playAlarm({},BirdCamera::read().center(4.f),now,true)?
            "正在试听乌鸫警戒声":"警戒录音暂不可用";
    } else if(active && demo && thrush.lastDemo!=preview.since) {
        thrush.lastDemo=preview.since;
        if(!thrush.start(previewEntity,preview.at,now,Voice::Blackbird,songIndex(preview.clip),true)) feedback="鸣唱录音暂不可用";
    }
    if(!thrush.playing) return;
    bool keep=active && now-thrush.since<duration(thrush.voice,3,thrush.take) && Whistle::audible();
    if(thrush.test) {
        keep=keep && selected==2 && !(cmd&(ClearBirds|ClearPreview));
        if(thrush.voice==Voice::Blackbird) keep=keep && demo && thrush.source==previewEntity;
        else keep=keep && !(cmd&(SongPreview|PlayPreview|WalkPreview|PullPreview));
    } else {
        keep=keep && std::any_of(flock.begin(),flock.end(),[&](const Resident& b){
            return b.kind==2 && b.e==thrush.source && (thrush.voice==Voice::Alarm ||
                    (b.anchored && b.started && songIndex(b.motion)==thrush.take));
        });
    }
    if(!keep) {thrush.stop();return;}
    const auto level=BlackbirdSound::mix(thrush.source.valid()?pos(thrush.source):BirdCamera::read().center(4.f));
    if(level.left+level.right<=0) {thrush.stop();return;}
#ifndef KF_TEST
    if(!blackbirdAudio.move(level)) {thrush.stop();blackbirdAudio.close();}
#endif
}
