#include "PowerArmorCore/Repository.h"
#include "PowerArmorUIBridge/VoicePolicy.h"
#include "PowerArmorCore/Landing.h"
#include "PowerArmorCore/MarkerSettle.h"
#include "PowerArmorCore/ServiceClock.h"
#include "PowerArmorCore/NativeDeploy.h"
#include "PowerArmorCore/DeployRoute.h"
#include "PowerArmorCore/InteractionPolicy.h"
#include "PowerArmorCore/ProbeCadence.h"
#include "PowerArmorPersistence/Codec.h"
#include "PowerArmorUIBridge/InputFence.h"
#include "PowerArmorUIBridge/NumericArgument.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "PowerArmorUIBridge/Locale.h"
#include "PowerArmorUIBridge/RenameClipboard.h"
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace Aozora::PA;
namespace P=Aozora::PA::Persistence;
std::size_t checks=0;
void Check(bool value,const char* name){++checks;if(!value)throw std::runtime_error(name);}
void U32(std::vector<std::byte>& bytes,std::uint32_t value){for(int n=0;n<4;++n)bytes.push_back(std::byte((value>>(n*8))&255));}
void Resign(std::vector<std::byte>& bytes){
    constexpr std::uint32_t table[]{0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
        0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c};
    std::uint32_t crc=0xffffffff;
    for(std::size_t i=0;i+4<bytes.size();++i){crc^=std::to_integer<std::uint32_t>(bytes[i]);crc=(crc>>4)^table[crc&15];crc=(crc>>4)^table[crc&15];}
    crc=~crc;
    for(int n=0;n<4;++n)bytes[bytes.size()-4+n]=std::byte((crc>>(n*8))&255);
}
void ReplaceSavedName(std::vector<std::byte>& bytes,std::string_view from,std::string_view to){
    std::size_t offset=0;
    for(;offset+from.size()<=bytes.size()-4;++offset){
        bool match=true;
        for(std::size_t i=0;i<from.size();++i)if(bytes[offset+i]!=std::byte(static_cast<unsigned char>(from[i])))match=false;
        if(match)break;
    }
    if(offset<4 || offset+from.size()>bytes.size()-4)throw std::runtime_error("name fixture missing");
    for(int i=0;i<4;++i)bytes[offset-4+i]=std::byte((to.size()>>(i*8))&255);
    bytes.erase(bytes.begin()+offset,bytes.begin()+offset+from.size());
    std::vector<std::byte> replacement;for(unsigned char ch:to)replacement.push_back(std::byte(ch));
    bytes.insert(bytes.begin()+offset,replacement.begin(),replacement.end());Resign(bytes);
}
void TestLanding(){
    struct Point {float x,y,z;};
    for(bool retry:{false,true}) {
        const auto search=[&](float wall,float ceiling,bool support,bool indoor=false) {
            return Core::SearchLanding(Point{0,0,0},0.f,retry,[=](Point a,Point b,float& fraction){
                if((a.y<wall && b.y>=wall)||(a.y>=wall && b.y<wall)) {fraction=0.5f;return true;}
                if(a.z<ceiling && b.z>=ceiling){fraction=0.5f;return true;}
                if(support && a.z>0 && b.z<=0){fraction=a.z/(a.z-b.z);return true;}
                return false;
            },true,nullptr,indoor);
        };
        int casts=0;
        auto noHit=[&](Point,Point,float&){++casts;return false;};
        auto forced=Core::SearchLanding(Point{12,13,14},0.f,retry,noHit,false);
        Check(casts==0 && forced.size()==7 && forced[1]==12 && forced[2]==(retry?203.f:188.f) &&
              forced[3]==18,"unchecked initial and retry skip all collision casts");
        Check(Core::SearchLanding(Point{0,0,0},std::numeric_limits<float>::infinity(),retry,noHit,false).size()==1,"invalid heading blocked");
        Core::LandingStats stats;
        Check(Core::SearchLanding(Point{0,0,0},0.f,retry,noHit,true,&stats).size()==1 && stats.ground==27,
            "no collision data diagnosed on every candidate");
        Check(search(1000,140,true,true).size()==7 && search(1000,140,true).size()==1,"indoor fallback only");
        Check(search(20,140,true,true).size()==1 && search(1000,108,true,true).size()==1,"compact wall and ceiling");
        Check(search(1000,120,true,true).size()==7,"central clearance below old envelope");
        Check(search(1000,500,false,true).size()==1,"body fallback still requires ground");
        for (bool intersect:{false,true}) {
            Core::LandingStats body;
            auto room=Core::SearchLanding(Point{0,0,0},0.f,retry,[=](Point a,Point b,float& f){
                if(a.z>0 && b.z<=0){f=a.z/(a.z-b.z);return true;}
                if(a.z==65 && b.z==65) return true;
                return intersect && a.z==70 && b.z==70;
            },true,&body,true);
            Check(intersect ? room.size()==1 && body.span==27 : room.size()==7 && body.bodyOnly,
                "allow rail but reject wall intersecting body");
        }
        for (float obstacle:{18.f,60.f}) {
            Core::LandingStats statsRoom;
            auto room=Core::SearchLanding(Point{0,0,0},0.f,retry,[=](Point a,Point b,float& f){
                if(a.z>0 && b.z<=0){f=a.z/(a.z-b.z);return true;}
                return (a.z<obstacle && b.z>obstacle) || (a.z==obstacle && b.z==obstacle);
            },true,&statsRoom,true);
            Check(obstacle==18.f ? room.size()==7 && statsRoom.bodyOnly : room.size()==1,
                "ignore low clutter but block torso obstruction");
        }
        auto open=search(1000,500,true);
        Check(open.size()==7 && open[2]==(retry?190.f:175.f),"open ground preserves distance order");
        Check(search(20,500,true).size()==1,"cannot place through a wall inside 64 units");
        auto side=search(100,500,true);
        Check(side.size()==7 && side[2]+32<100 && std::abs(side[1])>1,"choose a clear side with footprint margin");
        Check(search(1000,108,true).size()==1,"low ceiling blocks deployment");
        Check(search(1000,500,false).size()==1,"missing ground rejects deployment");
        auto corner=Core::SearchLanding(Point{0,0,0},0.f,retry,[](Point a,Point b,float& fraction){
            if(a.x>30 && a.y>145 && a.z<100 && b.z>100){fraction=.5f;return true;}
            if(a.z>0 && b.z<=0){fraction=a.z/(a.z-b.z);return true;}
            return false;
        });
        Check(corner.size()==7 && (corner[1]+32<=30 || corner[2]+32<=145),"corner obstruction rejects unsafe candidate");
    }
}
int main(){try{
    {
        using namespace std::chrono_literals;
        UI::VoicePolicy voice;
        const std::chrono::steady_clock::time_point t{};
        using V = UI::Voice;
        Check(voice.Allow(t,1,V::Open,true,true),"first open");
        Check(!voice.Allow(t+1s,1,V::Close,true,true),"quick close quiet");
        Check(voice.Allow(t+2s,1,V::Store,true,true),"first store independent of UI");
        Check(voice.Allow(t+3s,1,V::Deploy,true,true),"first deploy independent of store");
        Check(!voice.Allow(t+4s,1,V::Open,true,true),"reopen quiet");
        Check(!voice.Allow(t+6s,1,V::Store,true,true),"store quiet across reopen");
        Check(!voice.Allow(t+7s,1,V::Deploy,true,true),"deploy quiet across reopen");
        Check(voice.Allow(t+8s,1,V::SummonPrimary,true,true) && voice.Allow(t+8s,1,V::SummonPrimary,true,true),"primary deploy exempt");
        Check(voice.Allow(t+8s,1,V::RecallPrimary,true,true) && !voice.Allow(t+8s,1,V::RecallPrimary,false,true),"primary respects switch");
        Check(voice.Allow(t+9s,1,V::Close,true,true),"warehouse boundary independent of armor");
        Check(!voice.Allow(t+10s,1,V::Store,true,true),"batch extends quiet period");
        Check(!voice.Allow(t+11s,1,V::Deploy,false,true) && voice.Allow(t+12s,1,V::Deploy,true,true),"disabled events do not extend timer");
        Check(voice.Allow(t+15s,1,V::Store,true,true),"store resumes after five seconds");
        Check(voice.Allow(t+15s,2,V::Store,true,true),"new session resets history");
        Check(voice.Allow(t+15s,2,V::Store,true,false) && !voice.Allow(t+15s,2,V::Store,false,false),"repeat switch bypasses only cooldown");
        Check(voice.Allow(t+15s,2,V::Store,true,true),"no stale timer after bypass");
        Check(!UI::LegacyVoice{0,false}.Enabled() && !UI::LegacyVoice{3,true}.Enabled(),"legacy off and mute");
        Check(UI::LegacyVoice{4,false}.Index()==3 && UI::LegacyVoice{1,false}.Index()==0,"legacy voice pack mapping");
    }
    namespace Clip=UI::RenameClipboard;
    Check(UI::ConfirmEnabled(L"1") && UI::ConfirmEnabled(L"") && UI::ConfirmEnabled(L"off")
        && !UI::ConfirmEnabled(L"0") && !UI::ConfirmEnabled(L"FaLsE"),"routine confirmation defaults");
    const auto paste=[](std::wstring value){value+=L'\0';return Clip::Decode(value);};
    Check(paste(Clip::Encode("中日한글 Привет 😀"))=="中日한글 Привет 😀","clipboard Unicode round trip");
    Check(paste(L"A\r\nB\tC\nD\x7f")== "A B C D","flatten clipboard lines");
    Check(Clip::Decode(L"unterminated").empty() && paste(L"").empty(),"invalid clipboard blocks");
    Check(paste(std::wstring(1,0xd800)).empty() && paste(std::wstring(1,0xdc00)).empty()
        && Clip::Encode("\xed\xa0\x80").empty(),"invalid clipboard encodings");
    Check(paste(std::wstring(48,L'中')+L"😀test")==std::string(Clip::Decode(std::wstring(48,L'中')+L'\0'))+"😀",
        "bounded clipboard prefix preserves surrogate pair");
    Check(paste(std::wstring(5000,L'A'))==std::string(49,'A'),"paste has clipping indicator");

    TestLanding();
    {
        using Path=Core::DeployRoute;
        const auto lookup=[](std::uint32_t id,std::string_view plugin)->std::uint32_t {
            if(plugin=="DLCCoast.esm") return 0x07000000u+id;
            if(plugin=="DLCNukaWorld.esm") return 0x0A000000u+id;
            return 0;
        };
        auto route=[&](std::uint32_t world){return Core::FirstRoute(true,true,true,world,lookup);};
        Check(Core::FirstRoute(true,true,false,0,lookup)==Path::Native,"interior native");
        Check(Core::FirstRoute(false,true,true,0x3c,lookup)==Path::Local,"disabled local placement preserved");
        Check(Core::FirstRoute(true,false,true,0x3c,lookup)==Path::Papyrus,"explicit script override");
        for(auto world:{0x3cu,0x07000b0fu,0x0a00290fu,0x0a052931u,0x0a053c58u})
            Check(route(world)==Path::Native,"Commonwealth and playable DLC worlds");
        for(auto world:{0xa7ff4u,0x09000b0fu,0x07004ea4u,0x12345678u,0u})
            Check(route(world)==Path::Papyrus,"independent worlds script first");
        for(auto first:{Path::Native,Path::Papyrus}){
            Core::DeployPlan plan{first};
            for(unsigned mask=0;mask<31;++mask)
                Check(!plan.TryOther(mask&1,mask&2,mask&4,mask&8,mask&16) && !plan.switched &&
                    plan.route==first,"unsafe retry rejected");
            Check(plan.TryOther(true,true,true,true,true) && plan.route!=first,"safe route switch");
            Check(!plan.TryOther(true,true,true,true,true) && plan.route!=first,"at most one switch");
        }
        Pose original; original.cellID=0x7600080b;
        Pose changed=original;changed.disabled=true;changed.angle[2]=1.5f;
        Check(Core::AtBayOrigin(original,changed),"visibility and heading alone are not transfer");
        changed.position[1]=20.f;
        Check(!Core::AtBayOrigin(original,changed),"different position blocks retry");
        changed=original;changed.cellID=0;
        Check(!Core::AtBayOrigin(original,changed),"unknown parent blocks retry");
        changed=original;changed.worldID=0x3c;
        Check(!Core::AtBayOrigin(original,changed),"world change blocks retry");
    }
    {
        namespace L=Aozora::PA::UI::Locale;
        Check(L::Candidates("RU")==std::vector<std::string>{"en","ru"},"language suffix");
        Check(L::Candidates("zh-CN")==std::vector<std::string>{"en","cn","zh-cn"},"CHS suffix");
        Check(L::Candidates("de_DE")==std::vector<std::string>{"en","de","de_de"},"regional suffix");
        Check(L::Code("../xx")=="en","unsafe suffix rejected");
        Check(L::Decode("\xef\xbb\xbfПривет")=="Привет" && L::Decode("仓库")=="仓库","UTF-8 variants");
        std::wstring text=L"\ufeffПривет 仓库";
        Check(L::Decode(std::string_view(reinterpret_cast<const char*>(text.data()),text.size()*2))=="Привет 仓库","UTF16LE BOM");
        Check(L::Decode("\xff\xfeX").empty() && L::Decode("\xc0\xaf").empty(),"malformed bytes rejected");
        Check(L::Decode(std::string(70000,'x')).size()==70000 && L::Decode(std::string(L::Limit+1,'y')).empty(),"translation cap");
        L::Table table;
        L::Merge(table,"$APMU_A\tOne\r\n$APMU_B\tTwo\n");
        L::Merge(table,"$APMU_A\tОдин\n$APMU_B\t \n$FOREIGN\tIgnore");
        Check(L::Flatten(table)=="$APMU_A\tОдин\n$APMU_B\tTwo\n","per-key language fallback");
    }
    {
        Core::MarkerSettle marker;
        Check(!marker.Update(true,true,.24f,.58f),"left preview hidden while camera turns");
        Check(!marker.Update(true,true,.75f,.55f),"right preview hidden while camera turns");
        Check(!marker.Update(false,true,.42f,.5f),"first sample remains hidden");
        Check(!marker.Update(false,true,.50f,.5f),"unstable projected point stays hidden");
        Check(marker.Update(false,true,.505f,.5f),"reveal after stable point");
        Check(marker.Update(false,true,.55f,.5f),"normal tracking remains visible");
        Check(!marker.Update(true,true,.2f,.5f),"new turn hides old target");
        Check(!marker.Update(false,false,0,0),"offscreen clears visibility");
        Check(!marker.Update(false,true,.5f,.5f),"no stale coordinates after hide");
        Check(marker.Update(false,true,.5f,.5f),"stable marker returns");
    }
    Repository data;
    Check(data.slots.size()==50 && ValidRepository(data),"warehouse defaults");
    Check(data.Rename(1,"替换")==Error::ReservedName,"reserved primary");
    Check(data.Rename(51,"替换")==Error::InvalidSlot,"invalid slot");
    for(const auto& name:{std::string(""),std::string("   "),std::string("　"),std::string("bad\n"),std::string("\xc0\x80"),
         std::string("\xed\xa0\x80"),std::string("\xf4\x90\x80\x80"),std::string("\xe4\xb8"),std::string(49,'a')})
        Check(!ValidName(name),"invalid UTF8/name");
    Check(data.Rename(50,"核子世界收藏")==Error::None && ValidName("装甲😀"),"unicode last slot rename");
    Pose pose;pose.cellID=0x123;pose.position={10,20,30};pose.angle={0,0,1};
    Check(Begin(data,2,Action::Store,1,0xff001234,1,8,pose)==Error::None,"begin actual identity store");
    const auto prepared=data;
    Check(Begin(data,3,Action::Store,1,0xff002345,2,8,pose)==Error::Busy,"serializes duplicate operations");
    Check(data.Rename(2,"中途修改")==Error::Busy,"transaction slot rename blocked");
    Check(Commit(data,2,1,false,true)==Error::RecoveryRequired && data==prepared,"world not verified preserves record");
    Check(Commit(data,2,1,true,false)==Error::RecoveryRequired && data==prepared,"alias not verified preserves record");
    Check(Commit(data,2,99,true,true)==Error::StaleRequest,"wrong token rejected");
    Check(Commit(data,2,1,true,true)==Error::InvalidState,"cannot commit while binding");
    data.slots[1].journal.phase=Phase::Verifying;
    Check(Commit(data,2,1,true,true)==Error::None && data.slots[1].state==SlotState::Stored,"store commits");
    Check(Begin(data,3,Action::Store,1,0xff001234,2,8,pose)==Error::DuplicateIdentity,"duplicate identity rejected");
    auto& bay=data.slots[1];const auto name=bay.name;pose.disabled=true;
    Check(Begin(data,2,Action::Deploy,bay.revision, bay.frameID,3,8,pose)==Error::None,"deploy prepares rollback");
    Abnormal(bay,Error::MoveFailed);
    Check(bay.frameID==0xff001234 && bay.journal.original.disabled,"deployment failure preserves identity and original state");
    bay.journal.phase=Phase::Rollback;
    const auto saved=P::Encode(data);Repository loaded;
    Check(P::Decode(saved,loaded)&&loaded==data,"mid-rollback save roundtrip");
    CompleteRollback(bay);
    Check(bay.state==SlotState::Stored && bay.frameID==0xff001234 && bay.name==name,"rollback restores stored identity/name");
    Check(Begin(data,2,Action::Deploy,bay.revision,bay.frameID,4,8,pose)==Error::None,"retry deployment");
    bay.journal.phase=Phase::Releasing;
    Check(Commit(data,2,4,true,true)==Error::None && bay.frameID==0 && bay.name==name,"ordinary deploy releases only after verification");
    pose.disabled=false;
    Check(Begin(data,1,Action::BindPrimary,data.slots[0].revision,0xff009999,5,8,pose)==Error::None,"bind primary");
    auto& primary=data.slots[0];primary.journal.phase=Phase::Mutating;
    Check(Commit(data,1,5,true,true)==Error::None && primary.state==SlotState::PrimaryDeployed,"primary binding retained in world");
    {
        auto copy=data;
        Pose detached{}; detached.resolved=false;
        Check(Begin(copy,1,Action::UnbindPrimary,primary.revision,primary.frameID,6,8,detached)==Error::ReferenceMissing,"no detached unbind");
        Check(Begin(copy,1,Action::Recall,primary.revision,primary.frameID,6,8,detached)==Error::None && ValidRepository(copy),"detached recall journal");
    }
    Check(Begin(data,1,Action::Recall,primary.revision,primary.frameID,6,8,pose)==Error::None,"recall bound identity");
    primary.journal.phase=Phase::Verifying;Check(Commit(data,1,6,true,true)==Error::None,"recall commits");
    pose.disabled=true;
    Check(Begin(data,1,Action::UnbindPrimary,primary.revision,primary.frameID,7,8,pose)==Error::InvalidState,"cannot unbind hidden armor");
    Check(Begin(data,1,Action::Deploy,primary.revision,primary.frameID,7,8,pose)==Error::None,"deploy primary");
    primary.journal.phase=Phase::Verifying;
    Check(Commit(data,1,7,true,true)==Error::None && primary.frameID==0xff009999,"primary deploy does not delete binding");
    Reconcile(primary,1,primary.frameID,true,false);
    Check(primary.state==SlotState::PrimaryDeployed,"load recognizes deployed primary");
    Reconcile(primary,1,0,false,false);
    Check(primary.state==SlotState::Abnormal && primary.frameID==0xff009999,"missing ref is not empty");
    Reconcile(primary,1,0xff007777,true,false);
    Check(primary.state==SlotState::Abnormal && primary.frameID==0xff009999,"alias mismatch cannot replace identity");
    Reconcile(primary,1,primary.frameID,true,false);
    Check(primary.state==SlotState::Abnormal && primary.error==Error::ReferenceMissing,"ordinary scan retains original abnormal diagnosis");
    Check(ConfirmReconciled(primary,1,primary.frameID,true,false,false)==Error::RecoveryRequired,"recovery needs explicit confirmation");
    Check(ConfirmReconciled(primary,1,primary.frameID,true,false,true)==Error::None,"confirmed missing reference restored with exact live alias");
    primary.identityResolved=false;Reconcile(primary,1,primary.frameID,true,false);
    Check(primary.error==Error::FormMappingFailed,"failed mapping cannot use diagnostic ID");
    Slot orphan;orphan.name="孤立";Reconcile(orphan,50,0xff004444,false,false);
    Check(orphan.state==SlotState::Abnormal && orphan.frameID==0xff004444,"orphan alias protected");
    const auto bytes=P::Encode(data);Check(!bytes.empty(),"unresolved abnormal evidence can be saved");
    Check(P::Decode(bytes,loaded)&&loaded==data,"full state/name roundtrip");
    Repository target;target.Rename(3,"不可丢失");const auto original=target;
    for(std::size_t length=0;length<bytes.size();++length)
        Check(!P::Decode(std::span(bytes).first(length),target)&&target==original,"all truncation boundaries atomic");
    auto bad=bytes;bad[20]^=std::byte{1};
    Check(!P::Decode(bad,target),"valid-looking byte corruption rejected");
    bad=bytes;bad[4]=std::byte{99};Resign(bad);Check(!P::Decode(bad,target),"unknown version with valid CRC");
    bad=bytes;bad[8]=std::byte{51};Resign(bad);Check(!P::Decode(bad,target),"incorrect count with valid CRC");
    bad=bytes;bad[20]=std::byte{4};Resign(bad);Check(!P::Decode(bad,target),"unknown state with valid CRC");
    bad=bytes;bad[32]=std::byte{255};bad[33]=std::byte{255};Resign(bad);
    Check(!P::Decode(bad,target),"oversized name with valid CRC");
    data.Protect("损坏证据");
    Check(data.Rename(3,"覆盖")==Error::Protected,"protected cannot mutate");
    Check(P::Decode(P::Encode(data),loaded)&&loaded.protectedData,"protection latch survives save");
    Repository legacy;
    std::vector<std::byte> v1;U32(v1,0x55415041);U32(v1,1);U32(v1,50);
    for(const auto& slot:legacy.slots){U32(v1,0);U32(v1,0);U32(v1,1);U32(v1,static_cast<std::uint32_t>(slot.name.size()));
        for(unsigned char ch:slot.name)v1.push_back(std::byte(ch));}
    U32(v1,0);Resign(v1);Check(P::Decode(v1,loaded)&&loaded==legacy,"S1 v1 migration");
    auto oldV1=v1;ReplaceSavedName(oldV1,"Primary Power Armor","主动力甲");
    Check(P::Decode(oldV1,loaded)&&loaded==legacy,"Chinese S1 reserved label migrates to English without clearing bays");
    Repository english;english.Rename(50,"保留自定义名");
    Pose migrationPose;migrationPose.cellID=0x123;migrationPose.position={10,20,30};
    Check(Begin(english,2,Action::Store,english.slots[1].revision,0xff004321,71,9,migrationPose)==Error::None,"migration fixture binds actual identity");
    english.slots[1].journal.phase=Phase::Verifying;Commit(english,2,71,true,true);migrationPose.disabled=true;
    Check(Begin(english,2,Action::Deploy,english.slots[1].revision,0xff004321,72,9,migrationPose)==Error::None,"migration fixture preserves unfinished deployment journal");
    const auto customEnglish=english;
    auto oldV2=P::Encode(english);
    ReplaceSavedName(oldV2,"Primary Power Armor","主动力甲");
    ReplaceSavedName(oldV2,"Combat Reserve","战斗备用");
    ReplaceSavedName(oldV2,"Collection","收藏展示");
    ReplaceSavedName(oldV2,"Mission Reserve","任务备用");
    ReplaceSavedName(oldV2,"Empty Bay","空置机位");
    Check(P::Decode(oldV2,english)&&english==customEnglish,"Chinese v2 defaults migrate while custom UTF8 name survives");
    Check(P::Decode(P::Encode(english),english)&&english==customEnglish,"English renamed co-save roundtrip preserves custom UTF8");
    auto malformed=loaded;malformed.slots[2].frameID=0xff009999;
    Check(P::Encode(malformed).empty(),"empty slot cannot hide identity without transaction");
    auto forensic=loaded;forensic.Protect("duplicate aliases");
    for(auto& entry:forensic.slots)entry.state=SlotState::Abnormal;
    forensic.slots[4].frameID=123;forensic.slots[5].frameID=123;
    Check(P::Decode(P::Encode(forensic),target)&&target.protectedData&&target.slots[4].frameID==target.slots[5].frameID,
        "forensic duplicate identities survive protected save");
    UI::HeldButtons keys;keys.Observe(0,65,true);keys.Observe(2,65,true);
    keys.Observe(0,65,false);Check(!keys.Empty(),"keyboard release cannot erase controller held key");
    keys.Observe(2,65,false);Check(keys.Empty(),"restore only after all keys release");
    keys.Observe(0,17,true);keys.Observe(0,69,true);keys.Observe(0,69,false);
    Check(!keys.Empty(),"closing chord modifier also must release");
    keys.RemoveDevice(0);Check(keys.Empty(),"disconnected device cannot retain input lock");
    Repository cancellation;
    pose.disabled=false;
    Check(Begin(cancellation,2,Action::Store,1,0xff123456,23,8,pose)==Error::None,"pre-bind transaction begins");
    auto& unchanged=cancellation.slots[1];
    Check(CanCancelUnchanged(unchanged,false,true,true,0),"failed empty binding can cancel on exact empty alias proof");
    Check(!CanCancelUnchanged(unchanged,false,true,false,0),"missing alias record cannot prove cancellation");
    Check(!CanCancelUnchanged(unchanged,false,true,true,0xff789012),"different alias identity cannot be discarded");
    Check(!CanCancelUnchanged(unchanged,true,true,true,0),"world mutation keeps recovery path even at original pose");
    Check(!CanCancelUnchanged(unchanged,false,false,true,0),"unverified original world cannot cancel");
    unchanged.journal.phase=Phase::Verifying;
    Check(!CanCancelUnchanged(unchanged,false,true,true,0),"world verification phase cannot cancel by pre-bind policy");
    unchanged.journal.phase=Phase::Binding;
    CompleteRollback(unchanged);
    Check(unchanged.state==SlotState::Empty && !unchanged.frameID && unchanged.journal.phase==Phase::None,"safe empty cancellation fully restores original slot");
    unchanged.state=unchanged.expected=SlotState::Stored;unchanged.frameID=0xff123456;pose.disabled=true;
    Check(Begin(cancellation,2,Action::Deploy,unchanged.revision,unchanged.frameID,24,8,pose)==Error::None,"stored pre-world deployment begins");
    Check(CanCancelUnchanged(unchanged,false,true,true,unchanged.frameID),"unchanged stored slot cancels only with exact existing anchor");
    Check(!CanCancelUnchanged(unchanged,false,true,true,0),"lost stored anchor retains record");
    Abnormal(unchanged,Error::RollbackFailed);
    const auto risk=unchanged;
    Reconcile(unchanged,2,unchanged.frameID,true,true);
    Check(unchanged==risk,"ordinary recheck preserves failed rollback journal and diagnosis");
    Check(ConfirmReconciled(unchanged,2,unchanged.frameID,true,true,true)==Error::RecoveryRequired,"journal cannot be cleared by visibility-only recovery");
    Check(P::Decode(P::Encode(cancellation),loaded)&&loaded==cancellation,"protected recovery journal survives co-save roundtrip");
    CompleteRollback(unchanged);
    for(const auto error:{Error::RollbackFailed,Error::InvalidState,Error::AliasMismatch,Error::MoveFailed,Error::FormMappingFailed}){
        Abnormal(unchanged,error);const auto evidence=unchanged;
        Reconcile(unchanged,2,unchanged.frameID,true,true);
        Check(unchanged==evidence,"normal scan preserves high-risk diagnosis even when current visibility matches");
        Check(ConfirmReconciled(unchanged,2,unchanged.frameID,true,true,true)==Error::RecoveryRequired && unchanged==evidence,"no-journal high-risk recovery refused without original pose");
    }
    Abnormal(unchanged,Error::ReferenceMissing);
    const auto missing=unchanged;
    Check(ConfirmReconciled(unchanged,2,0xff999999,true,true,true)==Error::AliasMismatch && unchanged.error==Error::AliasMismatch && unchanged.frameID==missing.frameID,"explicit recheck escalates conflict without replacing original identity");
    Check(ConfirmReconciled(unchanged,2,unchanged.frameID,true,true,true)==Error::RecoveryRequired,"later alias match cannot erase proven conflict without original pose");
    Abnormal(unchanged,Error::ReferenceMissing);const auto visibilityEvidence=unchanged;
    Check(ConfirmReconciled(unchanged,2,unchanged.frameID,true,false,true)==Error::InvalidState && unchanged==visibilityEvidence,"explicit recheck still verifies original visibility");
    Check(ConfirmReconciled(unchanged,2,unchanged.frameID,true,true,true)==Error::None,"low-risk explicit proof can recover");
    Slot unbind;unbind.state=unbind.expected=SlotState::PrimaryDeployed;unbind.frameID=123;
    unbind.journal={Action::UnbindPrimary,Phase::Releasing,SlotState::PrimaryDeployed,12,8,pose};
    Check(CanCancelUnchanged(unbind,false,true,true,123),"failed primary unbind can cancel when exact original alias remains");
    Check(!CanCancelUnchanged(unbind,false,true,true,0),"unconfirmed alias clear cannot be treated as unchanged unbind");
    using SC=Core::ServiceClock;
    auto wall=SC::Time{}; SC clock;
    const auto start=clock.Update(wall,false);
    wall+=std::chrono::seconds(20);
    const auto afterStall=clock.Update(wall,false);
    Check(afterStall-start==std::chrono::milliseconds(250),"long game-thread stall does not spend twenty-second timeout budget");
    const auto prePause=clock.Update(wall,true);
    wall+=std::chrono::seconds(60);clock.Update(wall,true);
    Check(clock.Update(wall,false)==prePause,"pause and resume do not consume timeout budget");
    Core::PumpGate gate;auto ticket=gate.Start(clock.Now());
    Check(bool(ticket),"pump starts independently of Papyrus timer");
    Check(!gate.Start(clock.Now()+std::chrono::seconds(20)),"hung VM permits only one outstanding pump stack");
    ticket->store(Core::PumpStatus::Complete);
    Check(!gate.Start(clock.Now()+std::chrono::milliseconds(50)),"completed pump cannot exceed polling cadence");
    int dispatches=1;
    for(int i=1;i<=60;++i){
        wall+=std::chrono::milliseconds(100);
        const auto now=clock.Update(wall,false); // modal manager menu, Papyrus OnTimer absent
        ticket=gate.Start(now);
        Check(bool(ticket),"menu-mode native pump progresses without OnTimer");
        ticket->store(Core::PumpStatus::Complete);++dispatches;
    }
    Check(clock.Now()-prePause==std::chrono::seconds(6) && dispatches==61,"manager menu retains bounded timeout and pump progress");
    auto canceled=gate.Start(clock.Now()+std::chrono::milliseconds(100));
    Check(bool(canceled),"pump starts next request");canceled->store(Core::PumpStatus::Canceled);
    Check(bool(gate.Start(clock.Now()+std::chrono::milliseconds(200))),"canceled dispatch can retry without acknowledging alias success");
    Core::PumpGate loadedGate;auto oldTicket=loadedGate.Start(clock.Now());
    loadedGate={};auto newTicket=loadedGate.Start(clock.Now());
    oldTicket->store(Core::PumpStatus::Complete);
    Check(!loadedGate.Start(clock.Now()+std::chrono::seconds(10)) && newTicket->load()==Core::PumpStatus::Pending,
        "previous-load completion cannot unlock the current pending VM stack");
    {
        using namespace std::chrono_literals;
        Core::PumpGate fast;
        const auto t=clock.Now();
        auto first=fast.Start(t,1);
        Check(first && !fast.Start(t+1ms,2),"pending worker excludes urgent work");
        first->store(Core::PumpStatus::Complete);
        Check(!fast.Start(t+2ms,1) && !fast.Start(t+2ms),"same work and idle remain throttled");
        auto second=fast.Start(t+3ms,2);
        Check(bool(second),"fresh deployment stage bypasses throttle");
        second->store(Core::PumpStatus::Canceled);
        Check(!fast.Start(t+5ms,3) && fast.Start(t+103ms,3),"failure retains retry backoff");
        using D=Core::ArrivalDecision;
        Core::ArrivalWatch watch;
        Check(watch.Observe(t,true)==D::Wait && watch.Observe(t+740ms,true)==D::Wait,"old pose grace");
        Check(watch.Observe(t+741ms,false)==D::Wait && watch.Observe(t+800ms,true)==D::Wait,"interrupted old pose resets");
        Check(watch.Observe(t+1550ms,true)==D::Original,"stable original pose confirmed");
        using Core::DirectReadEligible;
        Check(DirectReadEligible(true,1,8,true,false,false),"primary deployment direct preflight");
        Check(DirectReadEligible(true,1,2,true,true,true),"primary direct final verification");
        Check(!DirectReadEligible(true,1,2,true,true,false),"never read final before arrival");
        Check(!DirectReadEligible(false,1,8,true,false,false),"baseline dispatch switch");
        Check(!DirectReadEligible(true,1,2,false,false,false),"recall excluded");
        for(int kind=1;kind<=8;++kind) {
            Check(!DirectReadEligible(true,2,kind,true,true,true),"ordinary slot remains standard");
            Check(!DirectReadEligible(true,1,kind,false,false,false),"no direct read outside deployment");
        }
        for(auto state:{Core::PumpStatus::Pending,Core::PumpStatus::Complete,Core::PumpStatus::Canceled}) {
            Check(!Core::NeedsReadFallback(state,true),"submitted reply blocks fallback");
            Check(Core::NeedsReadFallback(state,false)==(state!=Core::PumpStatus::Pending),"only ended unanswered reads retry");
        }
        Core::ModelRetry fastRetry;
        Check(!fastRetry.Due(t,true,true) && !fastRetry.Due(t+199ms,true,true),"exterior grace maintained");
        Check(!fastRetry.Due(t+200ms,true,false) && !fastRetry.Due(t+210ms,true,true),"matched cell resets early clock");
        Check(fastRetry.Due(t+410ms,true,true) && !fastRetry.Due(t+2s,true,true),"one early placement");
        Core::ModelRetry appeared;
        Check(!appeared.Due(t,true,true) && !appeared.Due(t+200ms,false,true) &&
              !appeared.Due(t+250ms,true,true),"model arrival cancels early clock");
        Core::ModelRetry retry;
        Check(!retry.Due(t,true) && !retry.Due(t+1199ms,true),"no early visibility retry");
        Check(!retry.Due(t+1200ms,false) && !retry.Due(t+1210ms,true),"pose loss resets observation");
        Check(retry.Due(t+2410ms,true),"continuous pose without model qualifies");
        retry.Disabled(t+2410ms);
        Check(retry.Pending() && !retry.Resume(t+2559ms),"visibility cycle waits on serviced clock");
        Check(retry.Resume(t+2560ms) && !retry.Pending(),"resume once after disabled interval");
        Check(!retry.Resume(t+3s) && !retry.Due(t+5s,true),"no duplicate visibility toggle");
        Check(retry.Recheck(t+4s) && !retry.Resume(t+4074ms),"blocked checks wait before resampling");
        Check(retry.Resume(t+4075ms) && retry.Recheck(t+4075ms),"transient recheck has another chance");
        Check(retry.Resume(t+4450ms) && !retry.Recheck(t+4450ms),"rechecks stop at original deadline");
        Check(!retry.Due(t+6s,true,true),"rechecks never authorize another disable");
        using Block=Core::RetryCheck;
        for(auto r:{Block::Identity,Block::Occupied,Block::Ownership,Block::Invalid,
                    Block::Warehouse,Block::CellChanged,Block::UnsafeLanding}) {
            Check(!Core::CanResample(r) && !Core::CanConfirmHidden(r),"unsafe check must protect");
        }
        Check(Core::CanResample(Block::PoseChanged) && !Core::CanConfirmHidden(Block::PoseChanged),"pose not proof of hidden storage");
        for(auto r:{Block::TooFar,Block::NoLanding})
            Check(Core::CanResample(r) && Core::CanConfirmHidden(r),"transient landing issue requires fresh alias");
        Core::ArrivalWatch model;
        Check(model.Observe(t,false)==D::Wait && model.Observe(t+29999ms,false)==D::Wait &&
              model.Observe(t+30s,false)==D::Protect,"unresolved arrival bounded after move");
    }
    {
        using namespace Aozora::PA;
        Slot nativeBay;
        nativeBay.state=SlotState::Stored;
        nativeBay.frameID=0xff0050a8u;
        nativeBay.journal={Action::Deploy,Phase::Mutating,SlotState::Stored,17,42,{}};
        Pose landing; landing.cellID=123;
        auto eligible=[&]{return Core::CanBeginNativeDeploy(nativeBay,17,42,nativeBay.frameID,nativeBay.frameID,landing,true,true);};
        Check(eligible(),"native warehouse deployment accepts matching dynamic ID");
        Check(!Core::CanBeginNativeDeploy(nativeBay,17,43,nativeBay.frameID,nativeBay.frameID,landing,true,true),"reject stale epoch");
        Check(!Core::CanBeginNativeDeploy(nativeBay,17,42,nativeBay.frameID,0,landing,true,true),"reject absent alias");
        Check(!Core::CanBeginNativeDeploy(nativeBay,17,42,nativeBay.frameID,nativeBay.frameID,landing,false,true),"reject occupied");
        Check(!Core::CanBeginNativeDeploy(nativeBay,17,42,nativeBay.frameID,nativeBay.frameID,landing,true,false),"reject distant player");
        for(auto op:{Action::Recall,Action::Store,Action::Recover}) {
            nativeBay.journal.action=op; Check(!eligible(),"native deployment excludes other operations");
        }
        nativeBay.journal.action=Action::Deploy;
        landing.disabled=true; Check(!eligible(),"reject disabled landing"); landing.disabled=false;
        nativeBay.journal.phase=Phase::Verifying; Check(!eligible(),"no second movement once verifying");
        Check(Core::MatchesHiddenTransaction(nativeBay,17,42,nativeBay.frameID,true),"confirmed hidden transaction");
        Check(!Core::MatchesHiddenTransaction(nativeBay,17,42,nativeBay.frameID,false),"reject changed anchor");
        Check(!Core::MatchesHiddenTransaction(nativeBay,18,42,nativeBay.frameID,true),"reject stale request");
        Check(!Core::MatchesHiddenTransaction(nativeBay,17,43,nativeBay.frameID,true),"reject stale epoch");
        Check(!Core::MatchesHiddenTransaction(nativeBay,17,42,1,true),"reject different frame");
        Pose hidden=landing; hidden.disabled=true;
        Check(Core::CanReposition(landing,hidden,landing),"same interior with disabled original");
        hidden.cellID=124;
        Check(!Core::CanReposition(landing,hidden,landing),"different interior blocked");
        hidden.worldID=landing.worldID=60;
        Check(Core::CanReposition(landing,hidden,landing),"exterior persistent parent allowed");
        Pose observed=hidden; observed.disabled=false;
        Check(Core::EarlyPlacementCandidate(true,observed,landing),"OG exterior differing parent");
        Check(!Core::EarlyPlacementCandidate(false,observed,landing),"other runtimes retain baseline");
        Check(!Core::EarlyPlacementCandidate(true,landing,landing),"matched cell retains baseline");
        Check(!Core::EarlyPlacementCandidate(true,hidden,landing),"disabled reference excluded");
        observed.worldID=0;
        Check(!Core::EarlyPlacementCandidate(true,observed,landing),"different space excluded");
        Pose nextLanding=landing; nextLanding.cellID=125;
        Check(!Core::CanReposition(landing,hidden,nextLanding),"do not follow player to another cell");
        nextLanding=landing; nextLanding.worldID=61;
        Check(!Core::CanReposition(landing,hidden,nextLanding),"reject world change");
        hidden.disabled=false;
        Check(!Core::CanReposition(landing,hidden,landing),"no relocation of enabled frame");
        struct Fake {
            std::string calls;
            bool disable=true, transfer=true;
            bool Disable(){calls+='D';return disable;}
            bool Transfer(){calls+='T';return transfer;}
            void Position(){calls+='P';}
            void Rotate(){calls+='R';}
            void Enable(){calls+='E';}
            void Refresh() = delete; // No manual queueing after Enable.
        } ops;
        Check(Core::RunNativeDeploy(ops) && ops.calls=="DTPRE","native move stops after Enable without forced 3D reload");
        ops.calls.clear();ops.transfer=false;
        Check(!Core::RunNativeDeploy(ops) && ops.calls=="DT","unconfirmed cell blocks placement");
        ops.calls.clear();ops.disable=false;
        Check(!Core::RunNativeDeploy(ops) && ops.calls=="D","disable failure blocks transfer");
    }
    using IS=Core::InteractionStatus;
    Check(Core::ClassifyInteraction(false,0,false,0,0)==IS::SourceUnavailable,"missing engine source cannot invent an aim target");
    Check(Core::ClassifyInteraction(false,1,true,123,123)==IS::SourceUnavailable,"stale value cannot compensate for unavailable engine source");
    Check(Core::ClassifyInteraction(true,0,true,123,123)==IS::NoResponse,"no fresh response cannot reuse an old target");
    Check(Core::ClassifyInteraction(true,1,true,123,123)==IS::Target,"one current engine response supplies a target");
    Check(Core::ClassifyInteraction(true,1,false,0,0)==IS::NoValue,"inactive optional distinguished from empty handle");
    Check(Core::ClassifyInteraction(true,1,false,123,123)==IS::NoValue,"inactive optional payload cannot become a target");
    Check(Core::ClassifyInteraction(true,1,true,0,0)==IS::EmptyHandle,"valid optional with zero raw handle is explicit");
    Check(Core::ClassifyInteraction(true,1,true,123,0)==IS::ResolveFailed,"nonzero raw handle with no reference is resolution failure");
    Check(Core::ClassifyInteraction(true,2,true,123,123)==IS::Ambiguous,"multiple replies cannot select last response silently");
    Check(Core::ClassifyInteraction(true,2,false,0,0)==IS::Ambiguous,"empty last reply cannot hide source ambiguity");
    Check(Core::ClassifyInteraction(true,32,true,123,123)==IS::Ambiguous,"many engine replies remain protected from selection");
    struct NumericValue {
        int kind;double number;
        bool IsInt()const{return kind==1;}bool IsUInt()const{return kind==2;}bool IsNumber()const{return kind==3;}
        std::int32_t GetInt()const{return static_cast<std::int32_t>(number);}
        std::uint32_t GetUInt()const{return static_cast<std::uint32_t>(number);}
        double GetNumber()const{return number;}
    };
    std::uint32_t parsed=77;
    Check(UI::ReadUInt32(NumericValue{1,1},parsed) && parsed==1,"AS3 int action accepted");
    Check(UI::ReadUInt32(NumericValue{2,50},parsed) && parsed==50,"AS3 uint bay accepted");
    Check(UI::ReadUInt32(NumericValue{3,123},parsed) && parsed==123,"AS3 Number revision accepted");
    Check(UI::ReadUInt32(NumericValue{2,4294967295.0},parsed) && parsed==0xffffffff,"full unsigned session preserved");
    Check(UI::ReadUInt32(NumericValue{3,0},parsed) && parsed==0,"zero revision accepted");
    Check(!UI::ReadUInt32(NumericValue{1,-1},parsed),"negative int rejected");
    Check(!UI::ReadUInt32(NumericValue{3,1.5},parsed),"fractional action rejected");
    Check(!UI::ReadUInt32(NumericValue{3,4294967296.0},parsed),"overflow rejected");
    Check(!UI::ReadUInt32(NumericValue{3,std::numeric_limits<double>::infinity()},parsed),"infinity rejected");
    Check(!UI::ReadUInt32(NumericValue{3,std::numeric_limits<double>::quiet_NaN()},parsed),"NaN rejected");
    Check(!UI::ReadUInt32(NumericValue{0,1},parsed),"string/bool coercion rejected");
    for(std::uint32_t bayNumber=1;bayNumber<=50;++bayNumber){
        Slot occupiedBay;occupiedBay.frameID=123;occupiedBay.state=occupiedBay.expected=SlotState::Stored;
        Reconcile(occupiedBay,bayNumber,123,true,true);
        Check(occupiedBay.state==SlotState::Stored,"all stored bays retain exact identity/state");
        Reconcile(occupiedBay,bayNumber,124,true,true);
        Check(occupiedBay.state==SlotState::Abnormal && occupiedBay.error==Error::AliasMismatch,"visibility never bypasses alias conflict in any bay");
    }
    Slot worn;worn.frameID=123;worn.state=worn.expected=SlotState::PrimaryDeployed;
    const auto wornBefore=worn;Reconcile(worn,1,123,true,true);
    Check(worn==wornBefore,"hidden deployed primary retains binding during transition");
    Reconcile(worn,1,123,true,false);
    Check(worn.state==SlotState::PrimaryDeployed,"exited primary resumes visible state");
    Reconcile(worn,1,123,true,true);
    Check(worn==wornBefore,"repeated hidden samples do not persist a false abnormal state");
    Reconcile(worn,1,124,true,true);
    Check(worn.state==SlotState::Abnormal && worn.error==Error::AliasMismatch,"hidden deployed primary still protects identity conflicts");
    worn.error=Error::InvalidState;
    Check(ConfirmReconciled(worn,1,123,true,false,true)==Error::RecoveryRequired,"old invalid state still requires additional evidence");
    Check(ConfirmReconciled(worn,1,123,true,true,true,true)==Error::InvalidState,"deployed repair cannot accept hidden frame");
    Check(ConfirmReconciled(worn,1,123,true,false,true,true)==Error::None,"explicit deployed evidence restores legacy primary");
    for(auto highRisk:{Error::RollbackFailed,Error::AliasMismatch,Error::MoveFailed}){
        worn.state=SlotState::Abnormal;worn.error=highRisk;
        Check(ConfirmReconciled(worn,1,123,true,false,true,true)==Error::RecoveryRequired,"deployed evidence cannot clear other high risk errors");
    }
    using TC=Core::TargetChannel;
    const auto choose=[](IS a, unsigned aid, IS c, unsigned cid, unsigned iid, bool frame=true, bool used=false, bool blocked=false){
        return Core::SelectTargetChannel(a,aid,c,cid,iid,frame,used,blocked);
    };
    Check(!Core::kReadOnlyTargetProbe,"functional candidate enables original transaction chain");
    Check(choose(IS::NoValue,0,IS::Target,123,123)==TC::Container,"observed AE container-only frame selected");
    Check(choose(IS::Target,123,IS::Target,123,123)==TC::Container,"matching channels select same frame");
    Check(choose(IS::Target,124,IS::Target,123,123)==TC::Conflict,"different current targets block capture");
    Check(choose(IS::NoValue,0,IS::Target,123,124)==TC::InvalidContainer,"inventory identity mismatch rejected");
    Check(choose(IS::NoValue,0,IS::Target,123,0)==TC::InvalidContainer,"unresolved inventory rejected");
    Check(choose(IS::NoValue,0,IS::Target,123,123,false)==TC::InvalidContainer,"ordinary container rejected");
    Check(choose(IS::NoValue,0,IS::Target,123,123,true,true)==TC::InvalidContainer,"already activated container rejected");
    Check(choose(IS::NoValue,0,IS::Target,123,123,true,false,true)==TC::None,"menu state blocks fresh selection");
    Check(choose(IS::Ambiguous,0,IS::Target,123,123)==TC::Conflict,"ambiguous activation cannot be hidden");
    Check(choose(IS::NoValue,0,IS::ResolveFailed,0,0)==TC::Conflict,"unresolved container is not no target");
    Check(choose(IS::Target,123,IS::NoValue,0,0)==TC::Activation,"activation-only path preserved");
    Check(choose(IS::NoValue,0,IS::NoValue,0,0)==TC::None,"looking away never reuses previous target");
    {
        using namespace std::chrono_literals;
        Core::ProbeCadence missed;
        auto time=Core::ProbeCadence::Clock::time_point{};
        missed.CaptureMiss();
        Check(missed.SampleDue(time) && !missed.SampleDue(time+84ms) && missed.SampleDue(time+85ms),"first miss quick resample");
        Check(missed.SampleDue(time+170ms) && !missed.SampleDue(time+419ms) && missed.SampleDue(time+420ms),"resume normal sampling");
    }
    Core::ProbeCadence probeRate;auto probeTime=Core::ProbeCadence::Clock::time_point{};
    Check(probeRate.SampleDue(probeTime),"first probe sample is immediate");
    Check(!probeRate.SampleDue(probeTime+std::chrono::milliseconds(100)),"probe cannot query every frame");
    Check(probeRate.SampleDue(probeTime+std::chrono::milliseconds(250)),"probe samples at 250 ms");
    Check(probeRate.ReportDue(probeTime,"same"),"first probe report visible");
    Check(!probeRate.ReportDue(probeTime+std::chrono::milliseconds(250),"same"),"unchanged targets do not spam each sample");
    Check(!probeRate.ReportDue(probeTime+std::chrono::milliseconds(4999),"same"),"unchanged probe report waits for heartbeat");
    Check(probeRate.ReportDue(probeTime+std::chrono::seconds(5),"same"),"probe heartbeat remains visible at 5 seconds");
    Check(probeRate.ReportDue(probeTime+std::chrono::milliseconds(5001),"different"),"target change logs without waiting another heartbeat");
    probeRate={};Check(probeRate.SampleDue(probeTime),"load reset permits immediate fresh sampling");
    UI::HeldButtons lostRelease;
    lostRelease.Observe(1,256,true);
    for(int i=0;i<120;++i) {
        Check(!lostRelease.ShouldFence(0,17,i==0) && !lostRelease.ShouldFence(2,17,i==0),
              "lost pointer release must not swallow keyboard or controller movement");
    }
    Check(!lostRelease.ShouldFence(1,256,true) && lostRelease.Empty(),"new click recovers missing pointer up");
    UI::HeldButtons transitionKeys;transitionKeys.Observe(0,69,true);
    Check(!transitionKeys.ShouldFence(0,1,true) && !transitionKeys.ShouldFence(2,69,false),"release fence cannot claim unrelated mouse/gamepad events");
    Check(transitionKeys.ShouldFence(0,69,false),"original held repeat/up is consumed until release");
    Check(!transitionKeys.ShouldFence(0,69,true) && transitionKeys.Empty(),"fresh press clears stale key after a lost release");
    transitionKeys.Observe(0,69,true);transitionKeys.Observe(2,65,true);transitionKeys.Clear();
    Check(!transitionKeys.ShouldFence(0,69,false) && !transitionKeys.ShouldFence(2,65,false),"takeover cannot leave old keyboard/gamepad release fences");
    std::cout<<"PASS "<<checks<<" checks (transactions, protection, names, v1 migration, v2 journal, truncation)\n";return 0;
}catch(const std::exception& error){std::cerr<<"FAIL "<<error.what()<<'\n';return 1;}}

