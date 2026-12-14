#include "stdafx.h"
#include "Story.h"
#include "OpenWorld.h"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace Story {
Campaign& Get(){static Campaign campaign;return campaign;}
ActorPoint HuntCenter(int role){const ActorPoint centers[]={{20.5f,20.5f},{28.5f,26.5f},{14.5f,46.5f},{48.5f,18.5f},{29.5f,64.5f},{62.5f,45.5f},{62.5f,65.5f}};return centers[std::max(0,std::min(FinalRole,role))];}
const wchar_t* BossName(int role){const wchar_t* names[]={L"",L"숲의 잔향",L"이끼 왕 슬라임",L"안개송곳니",L"무너진 파수꾼",L"가시 숲의 예언자",L"망각의 수호자"};return names[std::max(0,std::min(FinalRole,role))];}
void Campaign::Reset(){
    *this=Campaign{};
    nodes={
        {Kind::Reed,OpenWorld::VillageWorldPoint({20.6f,22.8f}),L"은빛 갈대"},
        {Kind::Reed,OpenWorld::VillageWorldPoint({20.4f,24.5f}),L"은빛 갈대"},
        {Kind::Reed,OpenWorld::VillageWorldPoint({21.7f,27.6f}),L"은빛 갈대"},
        {Kind::LakeRune,OpenWorld::VillageWorldPoint({22.1f,28.6f}),L"호수의 세 달"},
        {Kind::Record,{33.5f,31.5f},L"전쟁의 명부"},
        {Kind::Record,{50.5f,16.5f},L"지워진 초상"},
        {Kind::Record,{24.5f,57.5f},L"마지막 편지"},
        {Kind::TempleRune,OpenWorld::VillageWorldPoint({26,9.5f}),L"예배당 봉인"},
        {Kind::Altar,OpenWorld::VillageWorldPoint({20.7f,18}),L"기억의 분수"},
        {Kind::Footprint,OpenWorld::VillageWorldPoint({18,23.2f}),L"종 아래 남은 발자국"},
        {Kind::Footprint,OpenWorld::VillageWorldPoint({18,24.8f}),L"화단 곁 발자국"},
        {Kind::Footprint,OpenWorld::VillageWorldPoint({18,26}),L"호숫길의 발자국"},
        {Kind::Ribbon,OpenWorld::VillageWorldPoint({19,27.7f}),L"엘리안의 푸른 리본"},
        {Kind::LakeMemory,OpenWorld::VillageWorldPoint({21.4f,25.8f}),L"물에 남은 웃음소리"},
        {Kind::LakeMemory,OpenWorld::VillageWorldPoint({21.4f,28}),L"물에 남은 약속"},
        {Kind::OathLight,{31.5f,29.5f},L"꽃의 등불"},
        {Kind::OathLight,{35.5f,32.5f},L"종의 등불"},
        {Kind::OathLight,{37.5f,28.5f},L"별의 등불"},
        {Kind::NameStone,OpenWorld::VillageWorldPoint({17,14.8f}),L"이름의 돌 · 엘"},
        {Kind::NameStone,OpenWorld::VillageWorldPoint({18.5f,14}),L"이름의 돌 · 안"},
        {Kind::NameStone,OpenWorld::VillageWorldPoint({20,14.8f}),L"이름의 돌 · 리"}
    };
}
void Campaign::Advance(int next,const std::wstring& text,int coins,int xp){phase=next;gold+=coins;pendingXp+=xp/2;message=text;}
void Campaign::RingBell(){if(phase!=Bell)return;herbs=0;Advance(Missing,L"종이 울리자 니아는 빈 의자의 주인을 잊었다.\n니아에게 무슨 일이 있었는지 물어보세요.  보상: 18 골드",18,20);}
bool Campaign::Talk(int id){
    if(id==Nia&&phase==Missing){Advance(Footprints,L"니아: 의자 주인은 기억나지 않아. 그런데 어젯밤 누군가 호숫길로 걸어갔어.\n광장에서 호수로 이어지는 발자국 세 곳을 조사하세요.");return true;}
    if(id==Nia&&phase==Keepsake){
        if(!ribbonFound){message=L"니아: 발자국 끝에서 푸른 리본을 봤어. 바람에 날아가기 전에 찾아줘.";return true;}
        Advance(Outfit,L"니아: 이 매듭… 오빠 엘리안이 묶어 줬어. 이름은 기억나는데 얼굴은 떠오르지 않아.\n대장장이에게 검을, 약초꾼에게 회복약을 구해 숲으로 떠나세요.",8,12);
        if(boughtWeapon&&boughtPotion)Purchased(true);return true;
    }
    if(id==Ren&&phase==Patrol){
        if(patrolKills<4)message=L"렌: 종이 울린 뒤 슬라임과 늑대가 길을 막고 있어. 숲의 일반 몬스터 네 마리를 물리쳐 줘.";
        else Advance(Reeds,L"렌: 이제 호숫길은 안전해. 실종자의 흔적은 호수 서쪽 은빛 갈대에 남아 있더군.",12,20);return true;
    }
    if(phase==SealCraft&&(id==Smith||id==Orin)){
        if(id==Smith)smithReady=true;else herbsReady=true;
        if(smithReady&&herbsReady)Advance(TempleSeal,L"달빛 금속과 약초 향으로 기억의 등불을 완성했습니다.\n예배당의 벽화를 비추고 봉인을 해제하세요.",10,20);
        else message=id==Smith?L"브람: 네 문지기의 봉인 흔적으로 등불 틀을 만들었어. 오린에게 불씨를 받아 와.":L"오린: 달빛풀의 향이 사라진 기억을 붙잡아 줄 거야. 브람에게 등불 틀을 부탁하렴.";
        return true;
    }
    if(id==Nia&&phase==Return){returnedToNia=true;message=L"니아: 돌아왔구나. 이번에는 아무도 혼자 사라지지 않았으면 좋겠어.\n기억의 분수에 돌아온 이름들을 놓고 마을의 미래를 결정하세요.";return true;}
    if(id==Smith){panel=Panel::Blacksmith;panelMessage=SupplyReserve(true)>0?L"여행 준비 중에는 회복약 값 8 G가 남아야 검을 구입할 수 있습니다. 수련검은 20 G입니다.":L"검은 이곳에서만 구입할 수 있습니다. 구매 즉시 장착됩니다.";return true;}
    if(phase>=Council&&phase<Finished){
        unsigned bit=id==Mara?1:id==Iven?2:id==Nia?4:id==Orin?8:id==Sella?16:0;
        if(bit){
            bool fresh=(testimonies&bit)==0;testimonies|=bit;
            support=0;for(unsigned value=testimonies;value;value>>=1)support+=value&1;
            const wchar_t* text=id==Mara?L"마라: 한 사람의 이름을 종에 바치면 마을은 평온해졌지. 이번에는 네 이름이었다. 더는 숨기지 않겠네.":
                id==Iven?L"이벤: 수호자는 전쟁의 영혼들과 함께 봉인됐어. 봉인을 풀거나, 의식을 끊거나… 모두가 대가를 나눌 수도 있어.":
                id==Nia?L"니아: 오빠를 잊고 싶지 않아. 행복한 기억을 조금 잃더라도 모두가 함께 기억하면 안 될까?":
                id==Orin?L"오린: 꽃의 생명력이 어디서 왔는지 이제 알겠구나. 내 기억도 나누겠네. 다음 희생자는 없어야 해.":
                L"셀라: 지워진 이름들을 옷 안에 다시 수놓겠어. 한 사람에게 대가를 떠넘기지 말자.";
            message=std::wstring(text)+L"\n진실을 받아들인 주민 "+std::to_wstring(support)+L" / 5  ·  3명 이상이면 대가를 나눌 수 있습니다.";
            if(phase==Council&&(testimonies&3)==3)Advance(Names,message+L"\n광장 남쪽 이름의 돌에서 엘리안의 세 음절을 순서대로 되찾으세요.",30,45);
            else if(!fresh)message+=L"\n이 주민은 이미 뜻을 함께합니다.";
            if(id==Orin){panel=Panel::Herbalist;panelMessage=message;}
            return true;
        }
    }
    if(id==Orin){panel=Panel::Herbalist;panelMessage=SupplyReserve(false)>0?L"여행 준비 중에는 수련검 값 20 G를 남겨 주세요. 회복약 한 병은 8 G입니다.":L"직접 달인 회복약입니다. 한 병으로 체력 50을 회복합니다.";return true;}
    if(phase==Finished){
        const wchar_t* aftermath[]={L"종이 멎으니 계절의 바람이 불어오는군. 잊었던 사람들을 함께 기억하세.",L"올해도 평온하네. 자네는… 우리 마을에 처음 오는 여행자인가?",L"밤하늘의 빛들이 돌아갔어. 지워진 역사를 다시 적고 있네.",L"소중한 기억을 조금 잃었지만, 누구도 혼자 사라지지 않았네. 내일도 함께하세."};
        message=aftermath[ending];return true;
    }
    if(id==Iven&&phase>=Missing){message=phase<TempleSeal?L"이벤: 사라진 사람들의 이름은 숲의 세 기록에 남아 있어. 호수의 기억을 먼저 깨워야 읽을 수 있네.":L"이벤: 예배당의 꽃, 별, 종을 살펴봐. 꽃은 둘, 별은 하나, 종은 셋이야.";return true;}
    if(id==Mara&&phase>=Missing){message=L"마라: 마을을 지키는 종이란다. 우리는 늘 이렇게 해 왔어.\n말이 끝나자 촌장은 예배당을 바라보았다.";return true;}
    return false;
}
void Campaign::Purchased(bool weapon){
    if(weapon)boughtWeapon=true;else boughtPotion=true;
    if(phase==Outfit&&boughtWeapon&&boughtPotion)Advance(Echoes,L"준비를 마쳤습니다. 잔향의 숲 표지판을 따라가세요.\n숲의 잔향 3마리를 물리치고 기억 조각 3개를 주우세요.",0,15);
}
int Campaign::SupplyReserve(bool buyingWeapon)const{
    if(phase>Outfit)return 0;
    return buyingWeapon?(!boughtPotion?8:0):(!boughtWeapon?20:0);
}
bool Campaign::CanAffordSupply(bool buyingWeapon,int cost)const{return cost>=0&&gold>=cost+SupplyReserve(buyingWeapon);}
void Campaign::Kill(int role){
    if(phase==Patrol&&role==0){patrolKills=std::min(4,patrolKills+1);if(patrolKills==4)message=L"숲길의 몬스터 네 마리를 물리쳤습니다. 경비병 렌에게 돌아가세요.";}
    if(phase==Echoes&&role==1){echoKills=std::min(3,echoKills+1);if(echoKills==3&&echoShards>=3)Advance(Patrol,L"기억 속 목소리: 엘리안… 호수…\n호숫길을 막은 일반 몬스터 4마리를 처치하고 렌에게 보고하세요.",24,30);}
    if(phase==Watchers&&role>=2&&role<=5){unsigned bit=1u<<(role-2);if(!(defeatedBosses&bit)){defeatedBosses|=bit;++watcherKills;message=std::wstring(BossName(role))+L" 처치 · 네 숲의 봉인 "+std::to_wstring(watcherKills)+L" / 4";}
        if(watcherKills==4)Advance(SealCraft,L"네 문지기의 봉인 흔적을 모았습니다.\n브람과 오린에게 기억의 등불 제작을 부탁하세요.",48,45);}
    if(phase==Guardian&&role==FinalRole){bossDefeated=true;Advance(Return,L"수호자의 쇠사슬이 느슨해지고 잊힌 목소리가 돌아왔습니다.\n니아에게 귀환을 알린 뒤 마을 중앙 기억의 분수로 돌아가세요.",40,70);}
}
void Campaign::Shard(){if(phase==Echoes){echoShards=std::min(3,echoShards+1);if(echoKills==3&&echoShards==3)Advance(Patrol,L"기억 속 목소리: 엘리안… 호수…\n호숫길을 막은 일반 몬스터 4마리를 처치하고 렌에게 보고하세요.",24,30);}}
bool Campaign::EnemyActive(int role)const{return role==0||role==1&&phase==Echoes||role>=2&&role<=5&&phase==Watchers&&!(defeatedBosses&(1u<<(role-2)))||role==FinalRole&&phase==Guardian;}
bool Campaign::Active(size_t i)const{
    if(i>=nodes.size())return false;auto& n=nodes[i];
    return !n.taken&&(n.kind==Kind::Reed&&phase==Reeds||n.kind==Kind::Record&&phase==Records||n.kind==Kind::LakeRune&&phase==LakeSeal||n.kind==Kind::TempleRune&&phase==TempleSeal||n.kind==Kind::Altar&&(phase==Return||phase==Decision||phase==Finished)
        ||n.kind==Kind::Footprint&&phase==Footprints||n.kind==Kind::Ribbon&&phase==Keepsake||n.kind==Kind::LakeMemory&&phase==NameProof||n.kind==Kind::OathLight&&phase==Oath||n.kind==Kind::NameStone&&phase==Names);
}
int Campaign::Nearby(ActorPoint p)const{int found=-1;float best=1.5f;for(size_t i=0;i<nodes.size();++i)if(Active(i)){float d=std::hypot(nodes[i].p.x-p.x,nodes[i].p.y-p.y);if(d<best){best=d;found=int(i);}}return found;}
bool Campaign::Interact(ActorPoint p){
    int index=Nearby(p);if(index<0)return false;auto& n=nodes[index];
    if(n.kind==Kind::Footprint){n.taken=true;message=L"발자국은 누군가를 끌고 간 흔적이 아니라, 스스로 걸어간 흔적입니다.";
        if(Count(Kind::Footprint)==3)Advance(Keepsake,L"발자국이 호숫길에서 끊겼습니다. 끝에 남은 푸른 리본을 찾아 니아에게 돌려주세요.",6,8);return true;}
    if(n.kind==Kind::Ribbon){n.taken=true;ribbonFound=true;message=L"엘리안의 푸른 리본을 찾았습니다. 니아에게 돌려주세요.";return true;}
    if(n.kind==Kind::LakeMemory){n.taken=true;message=index==13?L"물속의 기억: ‘동생에게는 축제가 끝나면 돌아온다고 전해 줘.’":L"물속의 기억: ‘선택이라 부르면, 남은 이들이 덜 아파하겠지.’";
        if(Count(Kind::LakeMemory)==2)Advance(Records,message+L"\n숲의 명부·초상·편지에서 지워진 사람들의 진실을 조사하세요.",12,18);return true;}
    if(n.kind==Kind::OathLight||n.kind==Kind::NameStone){
        bool oath=n.kind==Kind::OathLight;int& step=oath?oathStep:nameStep;int first=oath?15:18;const int order[]={0,2,1};
        if(index!=first+order[step]){step=0;for(int i=first;i<first+3;++i)nodes[i].taken=false;
            message=oath?L"등불이 꺼졌습니다. 오래된 서약: 꽃의 생명 → 별의 영혼 → 종의 기억.":L"이름이 흩어졌습니다. 니아가 부르던 이름은 ‘엘 · 리 · 안’입니다.";return true;}
        n.taken=true;++step;message=oath?L"등불에 서약의 빛이 이어집니다.":L"이름의 음절이 돌아오고 있습니다.";
        if(step==3){if(oath)Advance(Watchers,L"서약이 열렸습니다. 꽃·별·종을 지키던 네 숲의 문지기를 물리치세요.",18,24);
            else Advance(Guardian,L"엘리안. 지워졌던 이름이 다시 이어졌습니다.\n숲 깊은 성역에서 마지막 수호자와 마주하세요.",16,24);}return true;
    }
    if(n.kind==Kind::Reed){n.taken=true;int count=0;for(auto& other:nodes)if(other.kind==Kind::Reed&&other.taken)++count;
        message=L"은빛 갈대 "+std::to_wstring(count)+L" / 3  ·  줄기 속에 누군가의 웃음소리가 맺혀 있다.";
        if(count==3)Advance(LakeSeal,L"갈대가 물결을 가리킵니다. 호수 남서쪽의 달 문양을 조사하세요.",16,25);
    }else if(n.kind==Kind::Record){n.taken=true;int count=0;for(auto& other:nodes)if(other.kind==Kind::Record&&other.taken)++count;
        const wchar_t* records[]={L"전쟁의 명부: 수호자는 전쟁이 끝난 날 봉인되었다. 그 뒤로 해마다 한 사람의 이름이 사라졌다.",L"지워진 초상: 니아와 엘리안. 그림 뒤에는 ‘꽃은 아직도 네 숨으로 핀다’라고 적혀 있다.",L"마지막 편지: 종은 죽음을 알리지 않는다. 남은 이들에게서 너를 지운다. 다음 여행자를 제물로 삼지 마라."};
        message=std::wstring(records[index-4])+L"\n찾은 기록 "+std::to_wstring(count)+L" / 3";
        if(count==3)Advance(Oath,message+L"\n명부 곁 세 등불을 꽃 → 별 → 종 순서로 밝혀 잊힌 서약을 복원하세요.",24,35);
    }else if(n.kind==Kind::LakeRune){panel=Panel::LakePuzzle;panelMessage=L"갈대의 노래: 어린 달이 떠오르고, 둥근 달이 차오른 뒤, 반쪽 달이 물에 잠긴다.";}
    else if(n.kind==Kind::TempleRune){panel=Panel::TemplePuzzle;panelMessage=L"벽화의 수수께끼: 두 송이 꽃이 한 별을 받치고, 세 번의 종소리가 이름을 감춘다.";}
    else {if(phase==Return){if(!returnedToNia)message=L"먼저 니아에게 무사히 돌아왔음을 알려 주세요.";
            else Advance(Decision,L"기억의 분수에 이름들이 돌아왔습니다.\n다시 E를 눌러 마을의 미래를 선택하세요.",0,12);return true;}
        panel=phase==Finished?Panel::Ending:Panel::EndingChoice;panelMessage=L"의식의 대가를 알게 된 지금, 어떤 미래를 택하겠습니까?";}
    return true;
}
void Campaign::Rune(int symbol){
    if(panel!=Panel::LakePuzzle||phase!=LakeSeal)return;
    const int answer[]={0,2,1};
    if(symbol!=answer[puzzleStep]){puzzleStep=0;panelMessage=L"물결이 문양을 지웠습니다. 처음부터 다시 눌러 보세요.\n어린 달 → 둥근 달 → 반쪽 달";return;}
    if(++puzzleStep==3){panel=Panel::None;Advance(NameProof,L"호수에 잊힌 이름들이 비칩니다. 엘리안은 선택받은 것이 아니라 바쳐졌다.\n호수 서쪽에 돌아온 두 기억의 물결을 수집하세요.",22,35);}
    else panelMessage=L"달의 빛이 이어집니다. "+std::to_wstring(puzzleStep)+L" / 3";
}
void Campaign::Turn(int row,int delta){if(panel==Panel::TemplePuzzle&&row>=0&&row<3)wheels[row]=(wheels[row]+delta+4)%4;}
void Campaign::SubmitTemple(){
    if(panel!=Panel::TemplePuzzle||phase!=TempleSeal)return;
    if(wheels!=std::array<int,3>{{2,1,3}}){panelMessage=L"봉인이 움직이지 않습니다. 벽화의 꽃·별·종의 수를 다시 읽어 보세요.";return;}
    panel=Panel::None;Advance(Council,L"기록 아래에는 당신의 이름이 새겨져 있습니다.\n꽃은 희생자의 생명, 밤하늘은 갇힌 영혼, 종은 기억을 지우는 신호였습니다.\n마라 촌장과 이벤에게 진실을 묻고 주민들의 뜻을 모으세요.",28,45);
}
bool Campaign::Choose(int choice){
    if(panel!=Panel::EndingChoice||phase!=Decision||choice<0||choice>3||choice==3&&!CanShare())return false;
    ending=choice;phase=Finished;panel=Panel::Ending;message=L"이야기를 마쳤습니다. 제단에서 결말을 다시 볼 수 있습니다.";return true;
}
std::wstring Campaign::Title()const{
    return phase==Finished?L"여정 완료":std::wstring(QuestTitle(QuestNumber()));
}
const wchar_t* QuestTitle(int number){
    const wchar_t* names[]={L"저녁 종",L"빈 의자의 이름",L"돌아오지 않는 발자국",L"작은 약속",L"여정의 준비",L"숲에 남은 잔향",L"파수대의 보고",L"물결에 맺힌 목소리",L"호수의 세 달",L"닿지 못한 이름",L"지워진 사람들",L"끊어진 서약",L"봉인의 문지기",L"기억의 등불",L"예배당의 벽화",L"함께 기억하는 사람들",L"흩어진 이름",L"마지막 수호자",L"돌아온 목소리",L"평화의 대가"};
    return names[std::max(1,std::min(QuestCount,number))-1];
}
int Campaign::QuestNumber()const{return phase<=Bell?1:std::min(QuestCount,phase-1);}
int Campaign::Count(Kind kind)const{int result=0;for(auto& n:nodes)if(n.kind==kind&&n.taken)++result;return result;}
std::wstring Campaign::Chapter()const{int n=QuestNumber();return n<=5?L"제1막 · 아름다운 마을":n<=10?L"제2막 · 사라진 흔적":n<=15?L"제3막 · 평화의 비밀":L"제4막 · 함께 맞을 새벽";}
std::wstring Campaign::Description()const{
    switch(phase){
    case Arrival:case Herbs:case Bell:return L"꽃이 지지 않는 마을. 촌장은 저녁 종에 올릴 달빛풀을 부탁한다.";
    case Missing:return L"종이 울린 뒤, 니아는 빈 의자의 주인이 누구였는지 떠올리지 못한다.";
    case Footprints:return L"누군가는 축제 전날 호수로 걸어갔다. 남겨진 발자국을 따라가 보자.";
    case Keepsake:return L"작은 리본의 매듭은 지워진 얼굴보다 오래 남아 있다. 약속의 주인을 찾아 주자.";
    case Outfit:return L"숲의 목소리를 쫓기 전에 검과 회복약이 필요하다. 상점에서 준비하자.";
    case Echoes:return L"숲의 잔향이 잊힌 이름을 되풀이한다. 기억 조각을 모으면 말을 이을 수 있다.";
    case Patrol:return L"종소리 뒤 숲길의 짐승들이 흥분했다. 안전한 길을 열어 호수로 향하자.";
    case Reeds:return L"은빛 갈대는 바람이 아닌 누군가의 숨으로 노래한다.";
    case LakeSeal:return L"갈대의 노래가 호수에 잠긴 세 달의 순서를 알려 준다.";
    case NameProof:return L"‘선택받은 사람’의 마지막 약속이 물 위로 돌아왔다. 흩어진 두 기억을 붙잡자.";
    case Records:return L"전쟁의 명부와 초상, 편지에는 주민들이 잊어버린 진실이 남아 있다.";
    case Oath:return L"꽃은 생명, 별은 영혼, 종은 기억. 세 등불에 서약의 뜻을 되돌려 놓자.";
    case Watchers:return L"네 문지기가 희생의 봉인을 지키고 있다. 각 숲에서 봉인을 약화시키자.";
    case SealCraft:return L"문지기의 흔적으로 만든 등불만이 예배당에 숨겨진 글자를 비출 수 있다.";
    case TempleSeal:return L"꽃·별·종을 새긴 벽화 뒤에 다음 희생자의 이름이 감춰져 있다.";
    case Council:return L"마을의 평화는 한 사람을 잊는 대가였다. 진실을 아는 이들에게 답을 묻자.";
    case Names:return L"사라진 사람에게 이름을 돌려주자. 니아의 오빠는 엘리안이었다.";
    case Guardian:return L"별을 붙잡은 수호자는 전쟁의 영혼들과 함께 갇혀 있었다. 마지막 봉인으로 향하자.";
    case Return:return L"수호자가 물러나고 잊힌 목소리가 돌아온다. 니아에게 귀환을 알리자.";
    case Decision:return L"누군가를 대신 바칠지, 희생을 끝낼지. 이제 마을의 미래는 당신의 선택에 달렸다.";
    default:return L"이번 여정의 결말: "+EndingTitle()+L". 기억의 분수에서 결말을 다시 읽을 수 있다.";}
}
std::wstring Campaign::Hint()const{
    if(phase==Footprints)return L"광장 → 남쪽 화단 → 호숫길. 반짝이는 발자국 앞에서 E.";
    if(phase==Keepsake)return ribbonFound?L"노란 표시가 가리키는 니아에게 E로 리본을 돌려주세요.":L"호숫길 끝 푸른 리본을 E로 찾으세요.";
    if(phase==Patrol)return patrolKills<4?L"숲의 일반 슬라임·늑대 4마리 처치. 경험치는 자동 적립됩니다.":L"마을의 경비병 렌에게 E로 보고하세요.";
    if(phase==Oath)return L"서약의 순서: 꽃의 생명 → 별의 영혼 → 종의 기억. 등불 앞에서 E.";
    if(phase==Names)return L"이름의 순서: 엘 → 리 → 안. 광장 남쪽 세 돌 앞에서 E.";
    if(phase==SealCraft)return L"브람과 오린에게 각각 E로 대화하세요. 추가 구매는 필요 없습니다.";
    if(phase==Arrival||(phase==Council&&!(testimonies&1)))return L"촌장님 집 현관에서 E로 입장한 뒤 집무실에서 대화하세요.";
    if(phase==Council)return L"이벤에게 진실을 확인하세요. 니아·오린·셀라의 동의도 선택적으로 모을 수 있습니다.";
    if(phase==LakeSeal||phase==TempleSeal)return L"문양을 E로 조사하세요. 퍼즐 창의 H는 힌트, R은 초기화입니다.";
    if(phase==Return)return returnedToNia?L"마을 중앙 기억의 분수를 E로 조사하세요.":L"먼저 니아와 대화하세요. 주민 동의는 최종 선택 전까지 더 모을 수 있습니다.";
    if(phase==Guardian||phase==Decision)return L"함께 나누는 결말: 주민 동의 "+std::to_wstring(support)+L" / 3 이상 필요. 니아·오린·셀라와 더 대화할 수 있습니다.";
    return L"노란 다이아몬드를 따라가세요. E 대화·조사 / J 기록 / Shift 달리기.";
}
std::wstring Campaign::Objective()const{
    if(phase==Arrival)return L"촌장님 집에 들어가 마라와 대화하기";
    if(phase==Herbs)return L"달빛풀 채집  "+std::to_wstring(herbs)+L" / 3";
    if(phase==Bell)return L"광장의 종에 달빛풀 놓기";
    if(phase==Missing)return L"빈 의자 곁의 니아와 대화하기";
    if(phase==Footprints)return L"호숫길의 발자국 조사  "+std::to_wstring(Count(Kind::Footprint))+L" / 3";
    if(phase==Keepsake)return ribbonFound?L"푸른 리본을 니아에게 돌려주기":L"발자국 끝의 푸른 리본 찾기";
    if(phase==Outfit)return !boughtWeapon?L"대장장이에게 수련검 구매  20 G":L"약초꾼에게 회복약 구매  8 G";
    if(phase==Echoes)return L"잔향 "+std::to_wstring(echoKills)+L" / 3   조각 "+std::to_wstring(echoShards)+L" / 3";
    if(phase==Patrol)return patrolKills<4?L"숲길 몬스터 처치  "+std::to_wstring(patrolKills)+L" / 4":L"경비병 렌에게 순찰 보고하기";
    if(phase==Reeds){int count=0;for(auto& n:nodes)if(n.kind==Kind::Reed&&n.taken)++count;return L"호수 서쪽의 은빛 갈대  "+std::to_wstring(count)+L" / 3";}
    if(phase==LakeSeal)return L"호수 남서쪽의 달 문양 순서 맞추기";
    if(phase==NameProof)return L"호수에 남은 기억 수집  "+std::to_wstring(Count(Kind::LakeMemory))+L" / 2";
    if(phase==Records){int count=0;for(auto& n:nodes)if(n.kind==Kind::Record&&n.taken)++count;return L"숲의 잊힌 기록 조사  "+std::to_wstring(count)+L" / 3";}
    if(phase==Watchers)return L"네 숲의 중간 보스  "+std::to_wstring(watcherKills)+L" / 4";
    if(phase==Oath)return L"서약의 등불 밝히기  "+std::to_wstring(oathStep)+L" / 3";
    if(phase==SealCraft)return !smithReady?L"브람에게 기억의 등불 틀 부탁하기":L"오린에게 기억의 불씨 받기";
    if(phase==TempleSeal)return L"옛 예배당에서 꽃·별·종의 봉인 풀기";
    if(phase==Council)return (testimonies&1)?L"조사자 이벤에게 진실 묻기":L"촌장님 집에서 마라에게 진실 묻기";
    if(phase==Guardian)return L"숲 깊은 봉인 수호자 물리치기";
    if(phase==Names)return L"엘리안의 이름 복원  "+std::to_wstring(nameStep)+L" / 3";
    if(phase==Return)return returnedToNia?L"기억의 분수에 돌아온 이름 놓기":L"니아에게 무사 귀환 알리기";
    if(phase==Decision)return L"마을 중앙 기억의 분수에서 선택하기";
    return EndingTitle();
}
std::vector<Task> Campaign::Tasks()const{
    if(phase==Footprints)return {{L"호숫길의 발자국 조사",Count(Kind::Footprint),3}};
    if(phase==Keepsake)return {{L"푸른 리본 회수",ribbonFound?1:0,1},{L"니아에게 리본 돌려주기",0,1}};
    if(phase==Patrol)return {{L"일반 슬라임·늑대 처치",patrolKills,4},{L"경비병 렌에게 보고",0,1}};
    if(phase==NameProof)return {{L"물에 남은 두 기억 수집",Count(Kind::LakeMemory),2}};
    if(phase==Oath)return {{L"꽃 → 별 → 종의 등불",oathStep,3}};
    if(phase==SealCraft)return {{L"브람에게 등불 틀 받기",smithReady?1:0,1},{L"오린에게 기억의 불씨 받기",herbsReady?1:0,1}};
    if(phase==Names)return {{L"이름의 돌 · 엘 → 리 → 안",nameStep,3}};
    if(phase==Return)return {{L"니아에게 귀환 알리기",returnedToNia?1:0,1},{L"기억의 분수로 돌아가기",0,1}};
    if(phase==Outfit)return {{L"대장간에서 무기 구매",boughtWeapon?1:0,1},{L"약초 상점에서 회복약 구매",boughtPotion?1:0,1}};
    if(phase==Echoes)return {{L"숲의 잔향 처치",echoKills,3},{L"기억 조각 수집",echoShards,3}};
    if(phase==Watchers){std::vector<Task> rows;for(int role=2;role<=5;++role)rows.push_back({BossName(role),defeatedBosses&(1u<<(role-2))?1:0,1});return rows;}
    if(phase==Herbs)return {{L"달빛풀 채집",herbs,3}};
    if(phase==Council)return {{L"마라 촌장에게 진실 확인",testimonies&1?1:0,1},{L"조사자 이벤에게 진실 확인",testimonies&2?1:0,1},{L"주민 동의 모으기 (선택)",std::min(3,support),3}};
    return {{Objective(),phase==Finished?1:0,1}};
}
std::wstring Campaign::Journal()const{
    return Chapter()+L"\n"+Description()+L"\n\n"+Objective()+L"\n\n"+Hint();
}
std::wstring Campaign::EndingTitle()const{const wchar_t* names[]={L"끊어진 종소리",L"아름다운 망각",L"별들이 돌아간 밤",L"함께 맞는 새벽"};return ending>=0&&ending<4?names[ending]:L"평화의 대가";}
std::wstring Campaign::EndingText()const{
    const wchar_t* text[]={
        L"당신은 종의 심장을 부쉈다. 영원하던 꽃들이 처음으로 졌고, 마을은 겨울과 불안을 되찾았다.\n\n니아는 오빠의 이름을 다시 불렀다. 돌아오지 않는 사람을 애도할 수 있게 되었다.\n\n평화의 마법은 무너졌지만, 다음 희생자는 없었다.",
        L"당신은 제단에 자신의 이름을 올렸다. 종이 울리자 여행자의 발자국과 이름이 기록에서 지워졌다.\n\n꽃은 다시 피었고 마을은 평온했다. 니아는 비어 있는 의자를 하나 더 닦았다. 왜인지는 알지 못했다.\n\n다음 해의 축제가 조용히 준비되고 있었다.",
        L"당신은 수호자를 묶은 이름들을 풀어 주었다. 전쟁의 영혼들이 밤하늘에서 내려와, 잊힌 사람들의 얼굴을 잠시 비추었다.\n\n수호자는 숲 너머로 사라졌고 마법도 함께 떠났다. 주민들은 희생 위에 세운 역사를 처음부터 다시 적었다.\n\n마을은 더 이상 완벽하지 않았다. 그곳에는 진실이 남았다.",
        L"주민들은 광장에 모여 지워진 이름을 하나씩 불렀다. 누구도 대신 바쳐지지 않았다.\n\n각자가 소중한 기억 한 조각을 내놓자, 수호자는 그 작은 대가들을 받아들였다. 꽃은 계절에 맞춰 피었고 밤하늘에는 평범한 별이 남았다.\n\n니아가 당신의 이름을 불렀다. 모두가 함께, 다음 새벽을 맞았다."
    };return ending>=0&&ending<4?text[ending]:L"";
}
Target Campaign::Goal(ActorPoint player)const{
    bool mayorNeeded=phase==Arrival||(phase==Council&&!(testimonies&1));
    if(OpenWorld::InMayorHouse()&&!mayorNeeded)return {OpenWorld::MayorExit(),L"광장으로 나가기",36,true};
    auto person=[&](int id,const wchar_t* name){
        if(id==Mara&&!OpenWorld::InMayorHouse())return Target{OpenWorld::MayorDoor(),L"촌장님 집 · 현관",155,true};
        return Target{npc[id],name,112,true};};
    if(phase==Arrival)return person(Mara,L"마라 촌장");
    if(phase==Bell)return {OpenWorld::VillageWorldPoint(OpenWorld::BellLayout()),L"광장의 종",142,true};
    if(phase==Herbs){Target result;float best=1e9f;for(int i=0;i<3;++i)if(!herbTaken[i]){float d=std::hypot(herbPoints[i].x-player.x,herbPoints[i].y-player.y);if(d<best){best=d;result={herbPoints[i],L"달빛풀",64,true};}}return result;}
    if(phase==Missing)return person(Nia,L"니아");
    if(phase==Keepsake&&ribbonFound)return person(Nia,L"니아 · 리본 돌려주기");
    if(phase==Patrol)return patrolKills>=4?person(Ren,L"경비병 렌 · 보고"):Target{HuntCenter(1),L"숲길의 일반 몬스터",65,true};
    if(phase==SealCraft)return !smithReady?person(Smith,L"브람 · 등불 틀"):person(Orin,L"오린 · 기억의 불씨");
    if(phase==Return&&!returnedToNia)return person(Nia,L"니아 · 귀환 알리기");
    if(phase==Oath||phase==Names){const int order[]={0,2,1};int index=(phase==Oath?15:18)+order[phase==Oath?oathStep:nameStep];return {nodes[index].p,nodes[index].name,72,true};}
    if(phase==Outfit)return !boughtWeapon?person(Smith,L"대장장이 브람"):person(Orin,L"약초꾼 오린");
    if(phase==Council)return (testimonies&1)?person(Iven,L"조사자 이벤"):person(Mara,L"마라 촌장");
    if(phase==Echoes||phase==Watchers||phase==Guardian){int role=phase==Echoes?1:FinalRole;
        if(phase==Watchers){float best=1e9f;for(int i=2;i<=5;++i)if(!(defeatedBosses&(1u<<(i-2)))){auto p=HuntCenter(i);float d=std::hypot(p.x-player.x,p.y-player.y);if(d<best){best=d;role=i;}}}
        return {HuntCenter(role),BossName(role),65,true};}
    Target result;float best=1e9f;for(size_t i=0;i<nodes.size();++i)if(Active(i)){float d=std::hypot(nodes[i].p.x-player.x,nodes[i].p.y-player.y);if(d<best){best=d;result={nodes[i].p,nodes[i].name,50,true};}}return result;
}
float Campaign::Progress()const{return phase==Finished?1.f:float(QuestNumber()-1)/QuestCount;}
void SelfTest(){
    auto require=[](bool condition){if(!condition)throw std::runtime_error("Story campaign regression");};
    Campaign c;c.Reset();require(!c.Interact(c.nodes[0].p));c.phase=Bell;c.herbs=3;c.RingBell();require(c.phase==Missing&&c.herbs==0);c.RingBell();require(c.gold==58);
    require(c.Talk(Nia)&&c.phase==Footprints);for(int i=9;i<=11;++i){require(c.Interact(c.nodes[i].p));require(!c.Interact(c.nodes[i].p));}require(c.phase==Keepsake);
    c.Talk(Nia);require(c.phase==Keepsake);require(c.Interact(c.nodes[12].p));c.Talk(Nia);require(c.phase==Outfit&&c.ribbonFound);
    c.Purchased(true);require(c.phase==Outfit);c.Purchased(false);require(c.phase==Echoes);
    c.Kill(0);require(c.echoKills==0);for(int i=0;i<3;++i){c.Kill(1);c.Shard();}require(c.phase==Patrol);
    c.Talk(Ren);require(c.phase==Patrol);for(int i=0;i<4;++i)c.Kill(0);c.Talk(Ren);require(c.phase==Reeds);
    for(int i=0;i<3;++i){require(c.Interact(c.nodes[i].p));c.Interact(c.nodes[i].p);}require(c.phase==LakeSeal);
    c.Interact(c.nodes[3].p);c.Rune(1);require(c.puzzleStep==0&&c.phase==LakeSeal);c.Rune(0);c.panel=Panel::None;c.Interact(c.nodes[3].p);require(c.puzzleStep==1);c.Rune(2);c.Rune(1);require(c.phase==NameProof);
    for(int i=13;i<=14;++i)require(c.Interact(c.nodes[i].p));require(c.phase==Records);
    for(int i=4;i<=6;++i)require(c.Interact(c.nodes[i].p));require(c.phase==Oath);
    c.Interact(c.nodes[16].p);require(c.oathStep==0);for(int i:{15,17,16})require(c.Interact(c.nodes[i].p));require(c.phase==Watchers);
    c.Kill(2);c.Kill(2);require(c.watcherKills==1);for(int role=3;role<=5;++role)c.Kill(role);require(c.phase==SealCraft);
    c.Talk(Smith);c.Talk(Smith);require(c.smithReady&&!c.herbsReady&&c.phase==SealCraft);c.Talk(Orin);require(c.phase==TempleSeal);
    c.Interact(c.nodes[7].p);c.SubmitTemple();require(c.phase==TempleSeal);for(int row=0;row<3;++row)for(int count=0;count<(row==0?2:row==1?1:3);++count)c.Turn(row);c.SubmitTemple();require(c.phase==Council);
    c.Talk(Mara);c.Talk(Mara);require(c.support==1);c.Talk(Iven);require(c.phase==Names&&c.support==2);
    c.Interact(c.nodes[19].p);require(c.nameStep==0);for(int i:{18,20,19})require(c.Interact(c.nodes[i].p));require(c.phase==Guardian);
    c.Kill(FinalRole);require(c.phase==Return);c.Interact(c.nodes[8].p);require(c.phase==Return);c.Talk(Nia);require(c.support==2);c.Interact(c.nodes[8].p);require(c.phase==Decision);
    c.Interact(c.nodes[8].p);require(!c.Choose(3));c.panel=Panel::None;c.Talk(Nia);require(c.CanShare());
    for(int ending=0;ending<4;++ending){auto copy=c;copy.panel=Panel::EndingChoice;require(copy.Choose(ending)&&copy.phase==Finished&&copy.ending==ending&&!copy.EndingText().empty());require(!copy.Choose(ending));}
    std::cout<<"STORY_SELFTEST PASS: twenty quests, tracks/ribbon/patrol/memories/oath/crafting/names/return, duplicate and early events, resumed puzzles, testimony gates, four endings\n";
}
}
