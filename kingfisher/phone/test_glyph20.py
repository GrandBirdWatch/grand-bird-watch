"""Offline character checks for the VISE debug menus of Grand Bird Watch.

Build and run in a private host. Does not load a VISE plugin or touch a game.
The atlas snapshot at EOF is only a membership test. It contains no font data.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = next(d for d in Path(__file__).resolve().parents if (d/"kingfisher/phone").is_dir())
PHONE = ROOT/"kingfisher/phone"
WORK = ROOT/"build/birdid/v20/glyph"
CXX = r'''
#undef NDEBUG
#include "MenuText20.h"
#include "StandardText.h"
#include "GlyphCompat20.h"
#include <cstdio>
#include <cstring>
#include <cassert>
#include <fstream>
#include <string>
#include <iterator>
namespace g=gbwglyph;
namespace m=gbwmenu;
namespace s=gbwstd;
unsigned lang;
void check(const char* raw,unsigned max) {
    if(!raw||!*raw) return;
    const char* translated=g::safe(raw,lang);
    assert(translated && *translated);
    std::printf("%u\t%s\n",max,translated);
}
void term(const m::Word& value,unsigned max){check(value[lang],max);}
template<unsigned N> void term(const m::Word (&values)[N],unsigned max){for(auto& v:values)term(v,max);}
void format(const char* a,const char* b,unsigned max=120) {
    char buffer[256]{};
    std::snprintf(buffer,sizeof buffer,"%s 15 / %s 123.5 m",a,b);
    check(buffer,max);
}
void exercise(const char* code,bool legacy=false){
    g::configure(code,legacy);
    for(unsigned game=0;game<13;++game) {
        lang=g::language(game);
        std::printf("@%s %d %u %u\n",code,int(legacy),game,lang);
        assert(lang<13);
        for(unsigned i=1;i<=60;++i) {
            check(m::label(i)[lang],80);
            check(m::hint(i,lang),240);
        }
        for(unsigned i=0;i<14;++i) {
            check(m::link(i)[lang],80);
            check(m::linkHint(i,lang),240);
        }
        // ALL_TERMS
        format(m::birds[lang],m::calls[lang]);
        format(m::newest[lang],m::nearest[lang]);
        format(m::ready[lang],m::views[4][lang]);
        format(m::ready[lang],s::inView[lang]);
        format(m::states[2][lang],s::up[lang]);
        format(s::wildCounts[lang],m::failed[lang]);
        for(auto& clip:m::clips)format(clip[lang],s::lookDown[lang]);
        for(auto& action:m::actions)format(action[lang],m::states[5][lang]);
        if(lang==12){
            // NATIVE_HINTS
            check("选择鸟种调试动作，或查看野生鸟、栖息地与图鉴。",240);
            check("等待在栖枝生成",120);
            check("夜鹭伸颈捕鱼 · 请选择平坦地面",120);
            check("乌鸫拔出并吞下蚯蚓 · 已完成",120);
            const char* hold[64]{};
            for(auto& v:hold)v=g::safe("栖息地地图",lang);
            for(auto v:hold) assert(std::strcmp(v,"生境地图")==0);
            assert(std::strstr(g::safe("夜鹭",lang),"Night Heron"));
        }
    }
}
int main(){
    assert(GetModuleHandleW(L"vise-menu.asi")==GetModuleHandleW(nullptr));
    std::ofstream("vise-menu-settings.json")<<R"({"ui":{"language":"zh-CN"}})";
    assert(g::refresh()&&!g::refresh()&&g::language(12)==12);
    std::ofstream("vise-menu-settings.json")<<R"({"ui":{"language":")";
    assert(!g::refresh()&&g::language(12)==12);
    std::ofstream("vise-menu-settings.json")<<R"({"ui":{"language":"en"}})";
    assert(g::refresh()&&g::language(12)==0&&g::language(10)==0);
    for(auto code:{"en","fr","zh-CN","zh-TW","ko-KR"})exercise(code);
    exercise("zh-CN",true);
    exercise("en",true);
}
'''


def fixture():
    terms=[]
    for filename,ns in ((PHONE/"MenuText18.h","m"),(PHONE/"MenuText20.h","m"),
                        (ROOT/"kingfisher/runtime/StandardText.h","s")):
        names = re.findall(r"\bconstexpr\s+Word\s+(\w+)\s*(?:\[\])?\s*\{", filename.read_text("utf8"))
        for name in names:
            limit = 240 if name in ("hints","pin","find","help") else 120 if name in ("periods","states") else 80
            terms.append(f"term({ns}::{name},{limit});")
    if len(terms)<85:
        raise RuntimeError("Incomplete menu catalogs")
    # The original Tequila .5 Chinese descriptions are carried forward by Menu20.
    native=[]
    controller=ROOT.parent/"build/tequila-native-port/bird-latest/kingfisher/runtime"
    for source in (PHONE/"GBWPhone8.cpp",PHONE/"GBWSections10.cpp",controller/"DebugMenu.h",controller/"Preview.h"):
        for label in re.findall(r'"([^"\n]+)"', source.read_text("utf8")):
            if re.search("[一-鿿]",label) and len(label.encode())<=240:
                native.append("check("+json.dumps(label,ensure_ascii=False)+",240);")
    if len(native)<100:
        raise RuntimeError("Incomplete .5 inputs")
    return CXX.replace("// ALL_TERMS","\n".join(terms)).replace("// NATIVE_HINTS","\n".join(native))


def run():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig",default=ROOT.parent/"npc-insults-to-compliments/build/zig-0.14.1/ziglang/zig.exe")
    args=parser.parse_args()
    if WORK.resolve()!=WORK:raise RuntimeError("Unsafe scratch path")
    WORK.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=WORK) as temp:
        d=Path(temp)
        source=d/"check.cpp"
        source.write_text(fixture(),encoding="utf8")
        exe=d/"check.exe"
        subprocess.run([args.zig,"c++","-std=c++20","-O1","-Wall","-Wextra","-Werror",
                        "-I",PHONE,"-I",ROOT/"kingfisher/runtime",source,"-o",exe],check=True)
        host=d/"vise-menu.asi"
        exe.rename(host)
        output=subprocess.run([host],cwd=d,capture_output=True,timeout=30)
        if output.returncode:
            raise RuntimeError(output.stderr.decode("utf8",errors="replace")[-800:])
        lines=output.stdout.decode("utf8").splitlines()
    combos=set()
    checked=0
    errors=[]
    for line in lines:
        if line.startswith("@"):
            profile,legacy,game,rendered=line[1:].split()
            game,rendered=int(game),int(rendered)
            combos.add((profile,legacy,game))
            expected=game
            if game==8 and profile!="ko-KR":expected=0
            if game in (9,10,12) and profile=="en":expected=0
            if game==9 and profile not in ("en","zh-TW"):expected=12
            if rendered!=expected: raise RuntimeError("Language mismatch "+line)
            alphabet=LATIN
            if profile!="en":alphabet+=COMMON
            alphabet+=EXTRA.get((profile,legacy),"")
            alphabet=set(alphabet)
            continue
        limit,text=line.split("\t",1)
        missing=set(text)-alphabet
        if missing or len(text.encode())>int(limit):
            errors.append(f"{profile} {legacy} {game} {limit} {text} {''.join(sorted(missing))}")
        checked+=1
    if errors:
        raise RuntimeError("Glyph or byte limit failures\n"+"\n".join(dict.fromkeys(errors))[:1600])
    if checked<20000 or len(combos)!=91: raise RuntimeError("Short test run")
    print(f"PASS GlyphCompat20, {len(combos)} language and font combinations, {checked} values, labels, controls, status, hints, old descriptions and interrupted profile updates")



# Measured offline from the VISE 1.1.0 D3D11 menu, tree e447e6cd609ea392f3ad6ba88ffd07c0f780cb84.
# overlay_d3d11.cpp blob 79a79f502365f385adca37c5bd2a2a43324d6eaf
# menu_i18n.cpp blob f27470cfe6abd084f4056d4ca9e87d5d0d52c07e
# Each set intersects the ranges requested by the real MenuI18n::collect_active_utf8_corpus
# and ImGui 1.91.6 GetGlyphRangesChineseSimplifiedCommon with both regular and bold font cmaps.
# Font families are Segoe UI, Microsoft YaHei and, for a Korean corpus on 1.1.0, Malgun Gothic.
# The 0.9.5 fixture runs its own menu_i18n.cpp without external language packs or Korean merge.
# CJK is seeded only for hosts reporting active_language_needs_cjk(). VISE setting "en" has no such seed.
# segoeui.ttf 704eada12961a27fd271f7d3b09e2066520e758390c1776744eff430fee30f6e
# segoeuib.ttf b169e636719880976a97e94e3b1cb3dbe5f4a38eabc037bf9f2a9165154c3ad2
# msyh.ttc d79c55e68b1131eea0cc1c47be4f572d964f28c682e143db2ad09c1e4cb07a3f
# msyhbd.ttc 4508821b3dffe01f0ef5e5326a3e60df705a44633858811f67b6982dce3f6ee6
# malgun.ttf 7a183cf1c6c56b9609fcc16eda8b5229fbc11758a21e669ec00343239b02192f
# malgunbd.ttf e8cbc0b2afcc14fb45dfb6086d5102c0b23a96e7b6e708f3122acde1b86c9082
# zh-CN.json 33e0b5506b59f00ece71622fc23c8eed210385d837ffdc3d16569d35d56cb1fe
# zh-TW.json c3541fd09e24452ab89f187eae707cdefeaea3bd628f450c6ec3a6445bfe7476
# ko-KR.json f1fcf4f1f645699759b65ff2b1e241f3e13b9ff852c1976f7b7c155ba5728c38

LATIN = (
    " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmno"
    "pqrstuvwxyz{|}~ ¡¢£¤¥¦§¨©ª«¬­®¯°±²³´µ¶·¸¹º»¼½¾¿ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖ×ØÙÚÛÜÝÞßà"
    "áâãäåæçèéêëìíîïðñòóôõö÷øùúûüýþÿĀāĂăĄąĆćĈĉĊċČčĎďĐđĒēĔĕĖėĘęĚěĜĝĞğĠġĢģĤĥĦħĨĩĪīĬĭĮįİ"
    "ıĲĳĴĵĶķĸĹĺĻļĽľĿŀŁłŃńŅņŇňŉŊŋŌōŎŏŐőŒœŔŕŖŗŘřŚśŜŝŞşŠšŢţŤťŦŧŨũŪūŬŭŮůŰűŲųŴŵŶŷŸŹźŻżŽžſƀ"
    "ƁƂƃƄƅƆƇƈƉƊƋƌƍƎƏƐƑƒƓƔƕƖƗƘƙƚƛƜƝƞƟƠơƢƣƤƥƦƧƨƩƪƫƬƭƮƯưƱƲƳƴƵƶƷƸƹƺƻƼƽƾƿǀǁǂǃǄǅǆǇǈǉǊǋǌǍǎǏǐ"
    "ǑǒǓǔǕǖǗǘǙǚǛǜǝǞǟǠǡǢǣǤǥǦǧǨǩǪǫǬǭǮǯǰǱǲǳǴǵǶǷǸǹǺǻǼǽǾǿȀȁȂȃȄȅȆȇȈȉȊȋȌȍȎȏȐȑȒȓȔȕȖȗȘșȚțȜȝȞȟȠ"
    "ȡȢȣȤȥȦȧȨȩȪȫȬȭȮȯȰȱȲȳȴȵȶȷȸȹȺȻȼȽȾȿɀɁɂɃɄɅɆɇɈɉɊɋɌɍɎɏЀЁЂЃЄЅІЇЈЉЊЋЌЍЎЏАБВГДЕЖЗИЙКЛМНОПР"
    "СТУФХЦЧШЩЪЫЬЭЮЯабвгдежзийклмнопрстуфхцчшщъыьэюяѐёђѓєѕіїјљњћќѝўџѠѡѢѣѤѥѦѧѨѩѪѫѬѭѮѯѰ"
    "ѱѲѳѴѵѶѷѸѹѺѻѼѽѾѿҀҁ҂҃҄҅҆҇҈҉ҊҋҌҍҎҏҐґҒғҔҕҖҗҘҙҚқҜҝҞҟҠҡҢңҤҥҦҧҨҩҪҫҬҭҮүҰұҲҳҴҵҶҷҸҹҺһҼҽҾҿӀ"
    "ӁӂӃӄӅӆӇӈӉӊӋӌӍӎӏӐӑӒӓӔӕӖӗӘәӚӛӜӝӞӟӠӡӢӣӤӥӦӧӨөӪӫӬӭӮӯӰӱӲӳӴӵӶӷӸӹӺӻӼӽӾӿԀԁԂԃԄԅԆԇԈԉԊԋԌԍԎԏԐ"
    "ԑԒԓԔԕԖԗԘԙԚԛԜԝԞԟԠԡԢԣԤԥԦԧԨԩԪԫԬԭԮԯḀḁḂḃḄḅḆḇḈḉḊḋḌḍḎḏḐḑḒḓḔḕḖḗḘḙḚḛḜḝḞḟḠḡḢḣḤḥḦḧḨḩḪḫḬḭḮḯḰ"
    "ḱḲḳḴḵḶḷḸḹḺḻḼḽḾḿṀṁṂṃṄṅṆṇṈṉṊṋṌṍṎṏṐṑṒṓṔṕṖṗṘṙṚṛṜṝṞṟṠṡṢṣṤṥṦṧṨṩṪṫṬṭṮṯṰṱṲṳṴṵṶṷṸṹṺṻṼṽṾṿẀ"
    "ẁẂẃẄẅẆẇẈẉẊẋẌẍẎẏẐẑẒẓẔẕẖẗẘẙẚẛẜẝẞẟẠạẢảẤấẦầẨẩẪẫẬậẮắẰằẲẳẴẵẶặẸẹẺẻẼẽẾếỀềỂểỄễỆệỈỉỊịỌọỎỏỐ"
    "ốỒồỔổỖỗỘộỚớỜờỞởỠỡỢợỤụỦủỨứỪừỬửỮữỰựỲỳỴỵỶỷỸỹỺỻỼỽỾỿ‐‑‒–—―‖‗‘’‚‛“”„‟†‡•…€←↑→↓↔"
)
COMMON = (
    " ․‥‧‰′″‵‹›※‼‾⁄　、。〃〄々〆〇〈〉《》「」『』【】〒〓〔〕〖〗〘〙〚〛〜〝〞〟〠〡〢〣〤〥〦〧〨〩〪〭〮〯〫〬〰〱〲〳〴〵〶〷〸〹〺〻〼〽〾〿ぁ"
    "あぃいぅうぇえぉおかがきぎくぐけげこごさざしじすずせぜそぞただちぢっつづてでとどなにぬねのはばぱひびぴふぶぷへべぺほぼぽまみむめもゃやゅゆょよらりるれろゎわゐゑ"
    "をんゔゕゖ゙゚゛゜ゝゞゟ゠ァアィイゥウェエォオカガキギクグケゲコゴサザシジスズセゼソゾタダチヂッツヅテデトドナニヌネノハバパヒビピフブプヘベペホボポマミムメモャ"
    "ヤュユョヨラリルレロヮワヰヱヲンヴヵヶヷヸヹヺ・ーヽヾヿ一丁七万丈三上下不与丑专且世丘丙业丛东丝丢两严丧个中丰串临丸丹为主丽举乃久么义之乌乎乏乐乒乓乔乖乘乙九乞"
    "也习乡书买乱乳了予争事二于亏云互五井亚些亡交亦产亩享京亭亮亲人亿什仁仅仆仇今介仍从仓仔他仗付仙代令以仪们仰件价任份仿企伍伏伐休众优伙会伞伟传伤伪伯估伴伶伸似但位"
    "低住体何余佛作你佣佩佳使侄例侍供依侦侧侨侮侵便促俊俗俘保信俩俭修俯俱倍倒倘候倚借倡倦债值倾假偏做停健偶偷偿傅傍储催傲傻像僚僵僻儿允元兄充兆先光克免兔党入全八公六"
    "兰共关兴兵其具典养兼兽内冈册再冒写军农冠冤冬冰冲决况冶冷冻净准凉减凑凝几凡凤凭凯凳凶出击刀刃分切刊刑划列刘则刚创初删判利别刮到制刷券刺刻剂剃削前剑剖剥剧剩剪副割"
    "劈力劝办功加务劣动助努劫励劲劳势勇勉勒勤勺勾勿匀包匆化北匙匠匪匹区医十千升午半华协单卖南博卜占卡卧卫印危即却卵卷卸厂厅历厉压厌厕厘厚原厦厨去县参又叉及友双反发叔"
    "取受变叙叛叠口古句另叨只叫召叮可台史右叶号司叹叼吃各合吉吊同名后吐向吓吗君吞否吧吨吩含听启吴吵吸吹吼呀呆呈告员呜呢周味呼命和咏咐咬咱咳咸咽哀品哄哈响哑哗哥哨哪哭"
    "哲唇唉唐唤售唯唱啄商啊啦喂善喇喉喊喘喜喝喷嗓嗽嘉嘱嘴器嚷嚼囊四回因团园困围固国图圆圈土圣在地场圾址均坊坏坐坑块坚坛坝坟坡坦垂垃垄型垒垦垫垮埋城域培基堂堆堡堤堪堵"
    "塌塑塔塘塞填境墓墙增墨壁壤士壮声壳壶处备复夏夕外多夜够大天太夫央失头夸夹夺奇奉奋奏奔奖套奥女奴奶奸她好如妄妇妈妖妙妥妨妹妻始姐姑姓委姜姥姨姻姿威娃娇娘娱婆婚婶嫁"
    "嫂嫌嫩子孔孕字存孙孝孟季孤学孩宁它宅宇守安宋完宏宗官宙定宜宝实审客宣室宪宫宰害宴宵家容宽宾宿寄密寇富寒察寨寸对寺寻导寿封射将尊小少尖尘尚尝尤就尸尺尼尽尾尿局层居"
    "屈届屋屑展属屠屡屯山屿岁岂岔岗岛岩岭岸峡峰崇崖崭川州巡工左巧巨巩差己已巴巷巾币市布帅帆师希帐帖帘帜帝带席帮常帽幅幕干平年并幸幻幼广庄庆床序库应底店庙府废度座庭康"
    "庸廉廊延建开异弃弄弊式弓引弟张弦弯弱弹强归当录形彩影役彻彼往征径待很律徐徒得御循微德心必忆忌忍志忘忙忠忧快念忽怀态怎怒怕怖怜思怠急性怨怪总恋恐恒恢恨恩恭息恰恳恶"
    "恼悄悉悔悟悠患悦您悬悲悼情惊惑惕惜惠惧惨惩惭惯惰想惹愁愈愉意愚感愤愧愿慈慌慎慕慢慧慨慰懂懒戏成我戒或战戚截戴户房所扁扇手才扎扑扒打扔托扛扣执扩扫扬扭扮扯扰扶批找"
    "承技抄把抓投抖抗折抚抛抢护报披抬抱抵抹押抽担拆拉拌拍拐拒拔拖拘招拜拢拣拥拦拨择括拳拴拼拾拿持挂指按挎挑挖挠挡挣挤挥挨挪振挺挽捆捉捎捏捐捕捞损捡换捧据捷掀授掉掌掏"
    "排掘掠探接控推掩揉描提插握揪揭援搁搂搅搏搜搞搬搭携摄摆摇摊摔摘摧摩摸撇撑撒撕撞撤播操擦攀支收改攻放政故效敌敏救教敞敢散敬数敲整文斑斗料斜斤斥斧斩断斯新方施旁旅旋"
    "族旗无既日旦旧旨早旬旱时旷旺昂昆昌明昏易星映春昨是昼显晃晋晌晒晓晕晚晨普景晴晶智暂暑暖暗暮暴曲更曾替最月有朋服朗望朝期木未末本术朱朴朵机朽杀杂权杆李杏材村杜束杠"
    "条来杨杯杰松板极构析枕林果枝枣枪枯架柄柏某染柔柜查柱柳柴柿标栋栏树栗校株样核根格栽桂桃框案桌桐桑档桥桨桶梁梅梢梦梨梯械梳检棉棋棍棒棕棚森棵椅植椒楚楼概榆榜榨榴槐"
    "槽模横樱橘橡欠次欢欣欧欲欺款歇歉歌止正此步武歪死歼殃殊残殖段殿毁毅母每毒比毕毙毛毫毯氏民气氧水永汁求汇汉汗江池污汤汪汽沃沈沉沙沟没沫河沸油治沾沿泄泉泊法泛泡波泥"
    "注泪泰泳泻泼泽洁洋洒洗洞津洪洲活洽派流浅浆浇浊测济浑浓浙浩浪浮浴海浸涂消涉涌涛涝润涨液淋淘淡深混淹添清渐渔渗渠渡渣温港渴游湖湾湿溉源溜溪滋滑滔滚满滤滥滨滩滴漂漆"
    "漏演漠漫潜潮澡激灌火灭灯灰灵灶灾灿炉炊炎炒炕炭炮炸点炼烂烈烘烛烟烤烦烧烫热焦焰然煌煎煤照煮熄熊熔熟燃燕燥爆爪爬爱父爷爸爹爽片版牌牙牛牢牧物牲牵特牺犁犬犯状犹狂狐"
    "狗狠狡独狭狮狱狸狼猎猛猜猪猫献猴猾率玉王玩环现玻珍珠班球理琴瑞璃瓜瓣瓦瓶甘甚甜生用甩田由甲申电男画畅界畏留畜略番疆疏疑疗疤疫疮疯疲疼疾病症痒痕痛痰瘦登白百皂的皆"
    "皇皮皱盆盈益盏盐监盒盖盗盘盛盟目盯盲直相盼盾省眉看真眠眨眯眼着睁睛睡督睬瞎瞒瞧矛知矩短矮石矿码砌砍研砖破础硬确碌碍碎碑碗碧碰磁磨示礼社祖祝神祥票祸禁福离禽禾秀私"
    "秃秆秋种科秒秘租秤秧秩积称移稀程稍税稠稳稻稼稿穗穴究穷空穿突窃窄窑窗窜窝立竖站竞竟章童竭端竹竿笋笑笔笛符笨第笼等筋筐筑筒答策筛筝筹签简算管箩箭箱篇篮籍米类粉粒粗"
    "粘粥粪粮粱精糊糕糖糟糠系素索紧紫累絮繁纠红纤约级纪纯纱纲纳纵纷纸纹纺纽线练组细织终绍经绑绒结绕绘给络绝绞统绢绣继绩绪续绳维绵绸绿缎缓编缘缝缠缩缴缸缺罐网罗罚罢罩"
    "罪置羊美羞羡群羽翁翅翠翻翼耀老考者而耍耐耕耗耳耻耽聋职联聚聪肃肆肉肌肚肝肠股肢肤肥肩肯育肺肾肿胀胁胃胆背胖胜胞胡胳胶胸能脂脆脉脊脏脑脖脚脱脸脾腊腐腔腥腰腹腾腿膀"
    "膊膏膛膜膝膨臂臣自臭至致舅舌舍舒舞舟航般舰舱船艇艘良艰色艳艺节芒芝芦芬花芳芹芽苍苏苗若苦英苹茂范茄茅茎茧茫茶草荐荒荡荣药荷莫莲获菊菌菜菠萄萌萍萝营落著葛葡董葬葱"
    "葵蒙蒜蒸蓄蓝蓬蔑蔬蔽蕉薄薪薯藏虎虏虑虚虫虹虽虾蚀蚁蚂蚊蚕蛇蛋蛙蛛蛮蛾蜂蜓蜘蜜蜡蜻蝇蝴蝶融螺蠢血行衔街衡衣补表衫衬衰袄袋袍袖袜被袭裁裂装裕裙裤裳裹西要覆见观规视览"
    "觉角解触言誉誓警计订认讨让训议讯记讲许论讽设访证评识诉诊词译试诗诚话诞询该详语误诱说诵请诸读课谁调谅谈谊谋谎谜谢谣谦谨谱谷豆象豪貌贝贞负贡财责贤败货质贩贪贫购贯"
    "贱贴贵贷贸费贺贼贿资赌赏赔赖赚赛赞赠赢赤走赴赵赶起趁超越趋趟趣足趴跃跌跑距跟跨跪路跳践踏踢踩踪蹄蹈蹦蹲躁身躬躲躺车轧轨转轮软轰轻载轿较辅辆辈辉输辛辜辞辟辣辨辩辫"
    "辰辱边辽达迁迅过迈迎运近返还这进远违连迟迫述迷迹追退送适逃逆选透逐递途逗通逝速造逢逮逼遇遍道遗遣遥遭遮遵避邀那邪邮邻郊郎郑部都鄙配酒酬酱酷酸酿醉醋醒采释里重野量"
    "金鉴针钉钓钞钟钢钥钩钱钳钻铁铃铅铜铲银铸铺链销锁锄锅锈锋锐错锡锣锤锦键锯锹锻镇镜镰长门闪闭问闯闲间闷闸闹闻阀阁阅阔队防阳阴阵阶阻阿附际陆陈降限陕陡院除险陪陵陶陷"
    "隆随隐隔隙障隶难雀雁雄雅集雕雨雪零雷雹雾需震霉霜霞露霸青静非靠面革鞋鞠鞭音韵页顶顷项顺须顽顾顿颂预领颈颗题颜额颠颤风飘飞食餐饥饭饮饰饱饲饶饺饼饿馅馆馋馒首香马驰"
    "驱驳驴驶驻驼驾骂骄骆验骑骗骡骤骨高鬼魂魄魔鱼鲁鲜鸟鸡鸣鸦鸭鸽鹅鹊鹰鹿麦麻黄黎黑默鼓鼠鼻齐齿龄龙龟！＂＃＄％＆＇（）＊＋，－．／０１２３４５６７８９：；＜＝＞？＠"
    "ＡＢＣＤＥＦＧＨＩＪＫＬＭＮＯＰＱＲＳＴＵＶＷＸＹＺ［＼］＾＿｀ａｂｃｄｅｆｇｈｉｊｋｌｍｎｏｐｑｒｓｔｕｖｗｘｙｚ｛｜｝～｟｠｡｢｣､･ｦｧｨｩｪｫｬｭｮｯｰ"
    "ｱｲｳｴｵｶｷｸｹｺｻｼｽｾｿﾀﾁﾂﾃﾄﾅﾆﾇﾈﾉﾊﾋﾌﾍﾎﾏﾐﾑﾒﾓﾔﾕﾖﾗﾘﾙﾚﾛﾜﾝﾞﾟﾡﾢﾣﾤﾥﾦﾧﾨﾩﾪﾫﾬﾭﾮﾯﾰﾱﾲﾳﾴﾵﾶﾷﾸﾹﾺﾻﾼﾽﾾￂￃￄ"
    "ￅￆￇￊￋￌￍￎￏￒￓￔￕￖￗￚￛￜ￠￡￢￣￤￥￦￨￩￪￫￬￭￮"
)
EXTRA = {
    ('zh-CN','0'): (
    "​‌‍⁇⁈⁉亨伊伎伦伽佐侠侣侯俏僧兹冥冯凌凹函刹剁剔勘募匕匝匣匿卉卓卢卦厄厢叭吱吻呕咖咪咿哇啜啡啤喀嘎嘟嘲嘶嘻嘿噬嚎圃坍坞坠坪垢垩埃墅墩夯夷奈奎奢妆妮姆娅娜婴媚"
    "媛宠寓尔屉屏履岚岬崎崛崩嵌巅巫帕帚帧弈弗弥弧彗徽忒恍恤惚惫慵憩懈戈戳戾扳扼抑拓拟拱挚措掷摞撬擅擎旭昔晰晾暇曜曹曼朦杖枚枭柑柚柠柯栅栈栓桩梭棘棺椭椰楞榄榛槌槟槿橄"
    "橙橱毂毋毗氛氨氮汐汹沥沮沼泣泵洛浏浦涡涤涵淇淫渍渝湛溃溅溶溺滞漱漾潟潭澈澜濒瀑炽烁烷烹焊焕焙煞熏熨爵犀犰狄狙狩狳猩猿獾玄玛玫玳珀珊琳瑁瑚瑜瑟瑰璀璨瓮瓷甸痴瘫瘾盔"
    "盹眺睫瞄瞬瞰矢砂砧砸砾硕硫碟碳磅磷礁祭秽穆穹笆箕篝篱篷簧簸粹绯缀缅缆缉缪署羁翔翘翡翰耙耶耸聊肋肖胎胥胧腕腮腻臀舵舶舷艾芙芯茨茬荆荧莉莎莓莱莽菇菱菲萨蒂蒲蔗蔡蕨蕾"
    "藤蘑蘸蚜蚝蜍蜕蜥蝎蝙蝠螃蟒蟹蟾袱裔裸褐褪诡诺豁豚豫豹豺貂账赁赋赫趄趔跄跤跷踉蹬躯轴辋辑迪逊逻逾遢邃邋邓邦郁郡酯醇钦钮钴铂铐铛铝铬锚锥镀镐镖镯镶阱陀陨隧雌霍霓霰霾"
    "靛靴靶韦频颓飓飙饪饵馈骏骰骷骸髅髓體髦髻鬓鬣魅魣鮰鰤鱿鲈鲍鲑鲡鲢鲤鲨鲭鲯鲱鲳鲷鲸鲹鲻鳃鳄鳅鳍鳐鳗鳝鸫鹤鹦黏鼎鼬국어한ﾠ�"
),
    ('zh-TW','0'): (
    "​‌‍⁇⁈⁉並佈佔備傳傷傾僅儀儲內冊凍刪剎劇動務募匣匯匿區參叭員啟單圍圖埠執場寫寬將專尋導屬帶幀庫廠強彈彎後徑復態應懸戰戲戶掃掛換搖擇擊擎擲擴攜敗敵數斷於時晰暫"
    "書桿棧極槍標橋機檔檢櫃欄殺氛氣氮汙沒況淨減測湊準溺滾滿漬漿潔濾為無煙熱燈燒爍牆牽狀狙獨獲現環畫發盤瞬確礎稱節篩篷簡籤紅級細組結絞統綁經綠維緊緋緒線緝縮翡聯胎脫腳"
    "臺與萊蓋藍藥號螢術衛衝補裝製複襲見視覺觀觸訂計訊記設許診註詢試認語誤調請證譯護讀變負貼資賬賽跡躍車軸載輕輛輪輸轉連進遊運過達遙遠適選邊銀銷鋒錄錢錯鍵鎖鏡鏢鐘長門"
    "閃閉開閒間閱關隊階險隱雙雜離電霰靜響頁頂項預頭題額類顯飛餘饋馬駁駕駛驗體鬆鬥點齊국어한ﾠ�"
),
    ('ko-KR','0'): (
    "​‌‍⁇⁈⁉○體가각간갈감갑값강갖같개갱거건걷걸검것겉게겔겨격견결겼경계고곡곧골곳공과관괄광괴교구국군굴굽권궤귀규균그근글금급기긴길김깁깃깅깊까깜깥깨꺼껐께꼬꽂"
    "꽃꾸꾼꿀꿇꿈꿉꿔뀌뀔뀝끄끈끌끕끗끝끼낌나낙낚난날남납났낮내낼냅냥너널넓넘넣네념노녹놀농높놓뇌누눈눌눕뉴늄느는늘능늦늪니닉닌닐님닙닛닝다닥단닫달담답당닿대댑더던덮"
    "데델도돈돌동돼됐되된될됨됩두둔둘둡둥뒤뒷드득든들듭등디딜딩딪따땀땅때떠떨떼또똥뚫뛰뜁뜨뜯뜻띄띠라락란랄람래랙랜랭략량러럭런럼럽렁레렌렛려력련렬렸령례로록론롤롬롭"
    "롯뢰료루룹류륙륜르른를름릅릎리릭린릴림립릿링마막만많말맑망맞매맨맴맵머먹먼멀멈메멧며면멸명모목몰몸못무문묻물뮤므미민밀밍및바박밖반받발밝밟밤방배백밴뱀뱅버벅번벌"
    "범법벗베벤벨벽변별병보복본볼봅봉부북분불붕붙브블비빈빌빙빛빠빨빼뺍뻑뽑쁨사삭산살삶삼삽삿상새색샌생샴샷서석섞선설섬섯성세센셀셋셔션소속손송쇄쇠수순술숨쉼쉽슈스슨"
    "슬슴습승시식신실심싯싱싸싹쌍썹쏘쏠쓰쓴쓸씁씨씩씻아악안앉않알암압았앙앞애액앤앱야약양어억언얻얼업없었에엑엔여역연열염엽영옅옆예오옥온올옮옴옵옷와완왔왕외왼요욕용"
    "우운울움웁웃워원월웠웨위윗유육윤율으은을음응의이익인일읽임입있잊자작잔잘잠잡장재쟁저적전절점접정젖제져졌조족존종좌죄주준줄줍중즉즐증지직진질짐집짓짙짝짧짱째쩍쩡"
    "쪼쪽쫓찌찍차착찬찰참찼창찾채책챕처척천철첩첫청체쳐초촉총촬최추축춘출춤춥충춰취츠측층치친칠침칩칭카칵칼캐캔캠캡커컨컬케켓켜켠코콘콜콥콩쿠퀘퀴큐크큰클큼키킬킵킷킹"
    "타탁탄탈탐탑탕태택탱터턴털테텔템토톱통퇴투튀튕튜트특튼틀티틱팀팅파팎판팔패팩퍼펀펄페펜펴편평폐포폭폰폴표풀품풉풍프픈플피픽핀필핏핑하한할함합핫항해햇했행향허험헛"
    "헤헬혀현혐형호혼홀홉홍화확환활황회획횟횡효후훈휘휠휩휴흉흐흑흔흙흠흡흰히힌힐힘힙ﾠ�"
),
    ('zh-CN','1'): (
    "亨伊伎伦伽佐侠侣侯俏僧兹冥冯凌凹刹剁剔勘募匕匝匣匿卉卓卢卦厄厢叭吱吻呕咖咪咿哇啜啡啤喀嘎嘟嘲嘶嘻嘿噬嚎圃坍坞坠坪垢垩埃墅墩夯夷奈奎奢妆妮姆娅娜婴媚媛宠寓尔屉屏履"
    "岚岬崎崛崩嵌巅巫帕帚帧弈弗弥弧彗徽忒恍恤惚惫慵憩懈戈戳扳扼抑拓拟拱挚措掷摞撬擅擎旭昔晰晾暇曹曼朦杖枭柑柚柠柯栅栈栓桩梭棘棺椭椰楞榄榛槌槟槿橄橙橱毂毋毗氛氨氮汐汹"
    "沥沮沼泣泵洛浏浦涡涤涵淇淫渍渝湛溃溅溶溺滞漱漾潟潭澜濒瀑炽烁烷烹焊焕焙煞熏熨爵犀犰狄狙狩狳猩猿獾玄玛玫玳珀珊琳瑁瑚瑜瑟瑰璀璨瓮瓷甸痴瘫瘾盔盹眺睫瞄瞬瞰矢砂砧砸砾"
    "硕硫碟碳磅磷礁祭秽穆穹笆箕篝篱篷簧簸粹绯缅缆缉缪署羁翔翘翡翰耙耶耸聊肋肖胎胥胧腕腮腻臀舵舶舷艾芙芯茨茬荆荧莉莎莓莱莽菇菱菲萨蒂蒲蔗蔡蕨蕾藤蘑蘸蚜蚝蜍蜕蜥蝎蝙蝠螃"
    "蟒蟹蟾袱裔裸褐褪诡诺豁豚豫豹豺貂账赁赋赫趄趔跄跤跷踉蹬躯轴辋辑迪逊逻逾遢邃邋邓邦郁郡酯醇钦钮钴铂铐铛铝铬锚锥镀镐镖镶阱陀陨隧雌霍霓霰霾靛靴靶韦频颓飓飙饪饵馈骏骰"
    "骷骸髅髓髦髻鬓鬣魅魣鮰鰤鱿鲈鲍鲑鲡鲢鲤鲨鲭鲯鲱鲳鲷鲸鲹鲻鳃鳄鳅鳍鳐鳗鳝鸫鹤鹦黏鼎鼬"
),
}

if __name__=="__main__":
    run()
