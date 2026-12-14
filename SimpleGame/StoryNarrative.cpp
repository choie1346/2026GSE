#include "stdafx.h"
#include "Story.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace Story {
const wchar_t* MemoryTitle(Memory id){
    const wchar_t* titles[]={L"여행자 명부",L"작은 종과 큰 종",L"매듭에 남은 사람",L"호수가 붙잡은 약속",L"전쟁이 끝난 자리",L"얼굴이 없는 초상",L"다음 여행자에게",L"첫 번째 기억 · 뿌리",L"두 번째 기억 · 송곳니",L"세 번째 기억 · 파수대",L"네 번째 기억 · 가시",L"달빛풀의 두 얼굴",L"당신의 이름",L"촌장의 겨울",L"세 사람의 서약",L"돌에 맡긴 이름",L"돌아온 웃음소리",L"니아의 대가",L"오린의 대가",L"셀라의 대가",L"선택 뒤에 남은 것"};
    int i=int(id);return i>=0&&i<int(Memory::Count)?titles[i]:L"기억의 기록";
}
const wchar_t* PledgeCost(int id){
    return id==Mara?L"어머니의 얼굴":id==Iven?L"스승과 처음 글을 읽던 날":id==Nia?L"엘리안의 웃음소리":id==Orin?L"딸과 처음 심은 달빛풀의 향기":id==Sella?L"어머니에게 배운 첫 자장가":L"";
}
std::vector<std::wstring> MemoryPages(Memory id,const Campaign& s){
    switch(id){
    case Memory::Arrival:return {
        L"촌장의 책상 위에는 두 권의 명부가 놓여 있다. 두꺼운 책에는 마을 사람들이, 얇은 책에는 여행자들이 적혀 있다.\n\n마라는 당신의 이름을 얇은 책 마지막 줄에 쓴다. ‘겨울 축제에 머물 손님은 꼭 기록해야 한단다.’",
        L"창밖의 꽃은 서리가 내려도 지지 않는다. 벽에는 ‘작은 종은 매일 저녁, 큰 종은 첫서리 축제에’라고 적혀 있다.\n\n마라는 말린 달빛풀 세 포기를 부탁한다. 마을을 지키는 향을 피워야 한다며, 당신의 시선을 명부에서 돌린다."};
    case Memory::EveningBell:return {
        L"종 밑 화로에서 달빛풀이 탄다. 푸른 향이 종의 안쪽으로 스며들자 작은 종소리가 광장을 훑는다.\n\n니아는 닦던 의자 앞에서 멈춘다. ‘여긴… 누구 자리였지?’ 당신은 방금 전까지 그 자리에 두었던 찻잔을 기억한다.",
        L"벽에 쓰인 말이 떠오른다. 작은 종은 매일 저녁, 큰 종은 첫서리 축제에.\n\n둘은 무엇이 다를까. 오늘 종소리 뒤에서 누군가를 잊어버린 니아에게, 그 답을 물어볼 수는 없다.",
        L"종이 지우는 것은 사람을 떠올리는 기억이다. 돌의 글자, 종이에 쓴 이름과 물건은 남는다.\n\n이름을 읽을 수 있어도 그 이름의 얼굴을 떠올릴 수는 없다. 물건에 밴 감정과 습관은 마지막까지 저항한다. 니아가 빈 의자를 닦는 것처럼."};
    case Memory::Ribbon:return {
        L"니아는 리본의 매듭을 더듬는다. 손가락은 풀고 묶는 법을 기억한다. ‘이 매듭은… 엘리안. 내 오빠 이름이야.’\n\n이름을 되찾아 읽었지만 얼굴은 떠오르지 않는다. 니아의 손은 먼저 떨리기 시작한다.",
        L"‘축제가 끝나면 돌아와서 이걸 다시 묶어 준댔어.’\n\n리본에는 세 갈래의 작은 매듭이 있다. 오빠가 광장 남쪽에서 돌을 깎던 날에도 이 리본을 차고 있었다고, 니아는 겨우 덧붙인다."};
    case Memory::LakeVoices:return {
        L"호수에는 엘리안이 떠나던 밤의 목소리가 남아 있다. ‘니아에게는 축제가 끝나면 돌아온다고 해 주세요.’\n\n그는 ‘선택받은 사람은 마을의 은인이 된다’는 말을 믿었다. 호숫길 끝에 닿아서야 귀환을 약속한 사람이 아무도 없음을 깨달았다.",
        L"마을에 가족이 없는 여행자는 누가 사라졌는지 묻는 사람이 적었다. 의식은 오래도록 외부인을 골랐다.\n\n지난겨울에는 여행자가 오지 않았다. 주민이었던 엘리안이 대신 뽑혔다. 니아의 슬픔은 종이 지우지 못한 마지막 흔적이 되었다."};
    case Memory::War:return {
        L"전쟁의 명부에는 굶주림과 습격으로 죽은 사람들의 이름이 빽빽하다. 마을은 숲의 수호자에게 피난처를 부탁했다.\n\n처음의 서약은 세 사람이 자신의 기억을 조금씩 맡기고, 수호자가 전쟁의 영혼을 달래는 것이었다.",
        L"작은 종은 매일 지난 희생자의 기억을 조금씩 지운다. 큰 종은 첫서리 축제에 새 희생자를 바친다. 엘리안은 지난겨울 사라졌고, 다음 큰 종은 아직 울리지 않았다.\n\n서약이 언제 바뀌었는지 적힌 다음 장은 뜯겨 있다. ‘세 사람이 맡긴 기억’이라는 글 위에는 깊은 칼자국이 남았다. 누가, 왜 원래의 약속을 고쳤을까."};
    case Memory::Portrait:return {
        L"초상에는 키가 다른 두 사람이 서 있다. 얼굴은 긁혀 있지만, 작은 쪽의 손목에 푸른 리본이 보인다. 그림 뒤에는 ‘니아와 엘리안’이라고 쓰여 있다.",
        L"종은 그림 자체를 지울 수 없었다. 희생을 숨기던 사람들이 얼굴을 긁어낸 것이다.\n\n남은 문장 하나는 지워지지 않았다. ‘꽃은 아직도 네 숨으로 핀다.’"};
    case Memory::Letter:return {
        L"엘리안의 마지막 편지다. ‘종은 내 이름을 네 머릿속에서 지우겠지. 그래서 내 이름을 돌 세 개에 나눠 두었어. 리본의 매듭 순서대로 불러 줘.’",
        L"‘내가 돌아올 수 없더라도, 누군가 있었다는 사실까지 사라지지는 않게 해 줘.\n\n다음 여행자에게도 전해 줘. 선택받았다는 말을 믿고 혼자 걸어가지 말라고.’"};
    case Memory::Roots:return {
        L"이끼 왕의 몸에서 오래된 겨울이 흘러나온다. 굶주린 아이들이 쓰러지고, 병사들이 마지막 식량을 가져간다.\n\n마을 사람들이 숲의 수호자 앞에 무릎을 꿇는다. ‘다시는 이 겨울을 겪지 않게 해 주세요.’",
        L"수호자는 세 사람이 스스로 내놓은 기억을 받아 꽃의 뿌리에 묻었다. 처음의 꽃은 죽은 사람의 생명이 아니라, 살아 있는 사람들이 나눈 대가로 피었다."};
    case Memory::Fangs:return {
        L"안개송곳니의 울음이 군화 소리로 바뀐다. 전쟁이 끝난 뒤에도 마을은 숲 밖을 두려워했다.\n\n새 촌장은 말한다. ‘모두가 조금씩 잊기보다, 아무도 기억하지 않을 한 사람이면 되지 않겠나.’",
        L"명부에서 여행자의 줄 하나에 금색 표시가 그어진다. 전쟁의 공포는 끝났지만, 사람들은 그 공포를 의식을 유지할 이유로 삼았다."};
    case Memory::Watch:return {
        L"무너진 파수꾼이 지키던 것은 마을의 문이 아니라 서약의 문장이었다. 돌 안쪽의 문장은 여러 번 고쳐져 있다.\n\n‘세 사람이 자유롭게 맡긴 기억’ 위로 ‘한 사람의 이름과 생명’이 덧새겨져 있다.",
        L"의식은 원래부터 희생을 요구하지 않았다. 바뀐 서약이 수호자에게 새겨져, 수호자는 스스로 멈출 수도 떠날 수도 없었다.\n\n그를 쓰러뜨리는 것만으로 서약이 사라지지는 않는다."};
    case Memory::Thorns:return {
        L"가시 숲의 예언자가 마지막 희생자의 밤을 보여 준다. 엘리안은 축제 전에 이름의 돌을 남겼다. 니아가 매듭의 순서를 기억하리라 믿었다.",
        L"‘나는 은인이 되고 싶었던 게 아니야. 니아가 다음 겨울을 맞았으면 했어.’\n\n그가 원한 것은 자신을 대신할 다음 희생자가 아니었다. 가시는 빛나는 세 조각으로 흩어진다."};
    case Memory::Lantern:return {
        L"오린은 달빛풀을 태우지 않고 등불의 물에 천천히 우린다. ‘향을 종 안에 가두면 기억을 끌어내지만, 생풀을 달이면 남은 기억을 붙잡지.’",
        L"당신이 처음 가져다준 풀은 망각의 향이 되었다. 브람과 오린이 만든 이번 등불은 같은 풀로 숨겨진 이름을 드러낸다.\n\n도구는 같아도 누구의 뜻을 위해 쓰느냐가 달랐다."};
    case Memory::MarkedName:return {
        L"등불을 비추자 벽화 밑 얇은 명부가 드러난다. 가장 마지막 줄에는 당신의 이름이 있다. 촌장의 책상에서 보았던 바로 그 필체다.",
        L"다음 큰 종에 바쳐질 사람. 마을에 당신을 기억해 줄 사람이 적다는 것이 선택의 이유였다.\n\n당신은 아직 살아 있다. 큰 종이 울리기 전에 서약의 결말을 바꿀 수 있다."};
    case Memory::Mayor:return {
        L"마라는 장롱 깊숙이 둔 빈 액자를 꺼낸다. ‘의식이 멎었던 첫겨울, 나는 어머니를 잃었어. 굶주림이 돌아올까 두려웠지.’",
        L"‘지난겨울 엘리안이 뽑혔을 때도, 이번에 네 이름을 적을 때도 마을을 지킨다고 말했어. 그 말로 내가 두려워하는 것을 감췄구나.’\n\n두려움은 있었지만, 사람을 속여 바친 선택까지 정당해지지는 않는다.",
        L"마라는 처음으로 자기 몫을 말한다. ‘서약을 나눌 수 있다면 어머니의 얼굴을 내놓겠네. 이름과 사랑했다는 사실은 기록으로 지키겠어. 이번에는 남에게 대신 지게 하지 않겠다.’"};
    case Memory::Witnesses:return {
        L"이벤이 원래 서약의 문장을 읽는다. ‘꽃·별·종을 증언하는 세 사람이, 자유롭게 자신의 기억을 맡긴다.’\n\n그래서 최소 세 사람의 동의가 필요하다. 이름을 대신 바치는 것도, 동의 없이 기억을 빼앗는 것도 같은 잘못이다.",
        L"이벤은 스승과 처음 글을 읽던 날을 내놓겠다고 한다. 니아·오린·셀라도 무엇을 잃을지 알고 자기 뜻으로 답해야 한다.\n\n서약을 끊으면 새 희생은 멎지만 영혼은 봉인에 남는다. 수호자를 해방하면 영혼도 떠나고 마을을 감싸던 장벽까지 사라진다."};
    case Memory::RestoredName:return {
        L"‘엘. 리. 안.’ 세 돌의 글자가 하나의 이름으로 이어진다. 편지에 남긴 약속이 이제야 작동한다.\n\n니아의 목소리가 기억 속에서 들린다. ‘오빠, 마지막 매듭은 늘 내 손으로 묶게 해 줬지.’",
        L"엘리안의 웃음소리가 잠깐 돌아온다. 죽은 사람은 돌아오지 않지만, 그가 있었다는 사실과 남겨진 약속은 돌아올 수 있다.\n\n숲 깊은 수호자가 당신의 이름을 부른다. 이제 남은 것은 이 의식을 어떤 방식으로 끝낼지 결정하는 일이다."};
    case Memory::Return:return {
        L"니아는 리본을 스스로 묶는다. ‘오빠가 무사히 돌아왔다는 거짓말은 하지 않아도 돼. 이제는 누구를 기다렸는지 알고 싶어.’",
        L"‘돌 덕분에 웃음소리가 잠깐 들렸어. 오빠가 사라진 일은 바꿀 수 없지만, 다음 사람이 혼자 사라지게 두고 싶지는 않아.’\n\n니아는 당신이 돌아왔음을 확인하고 기억의 분수로 길을 비킨다."};
    case Memory::PledgeNia:return {
        L"니아가 리본을 내민다. ‘내가 내놓을 것은 오빠의 웃음소리야. 어렵게 되찾은 기억이라 더 무섭지만, 다른 사람을 대신 바치지는 않을래.’",
        L"웃음소리를 잃어도 엘리안의 이름, 오빠였다는 사실과 리본은 남는다. 기억의 일부를 잃는다고 사랑했던 사실까지 없어지는 것은 아니다.\n\n니아는 그 차이를 알고 동의했다."};
    case Memory::PledgeOrin:return {
        L"오린은 작은 씨앗 주머니를 꺼낸다. 딸과 처음 달빛풀을 심은 봄의 것이다. ‘약을 만드는 지식이 아니라, 그날 꽃에서 맡았던 향을 내놓겠네.’",
        L"딸이 있었다는 사실과 함께 만든 정원은 남는다. 다만 그 봄을 같은 향으로 떠올릴 수는 없게 된다. 오린은 잊지 않도록 주머니에 날짜를 적는다."};
    case Memory::PledgeSella:return {
        L"셀라는 작은 천에 어머니의 이름을 수놓는다. ‘내 몫은 어머니에게 배운 첫 자장가야. 가사를 남겨도, 어머니 목소리로 듣던 기억은 돌아오지 않겠지.’",
        L"‘그러니 이름은 더 많이 남겨야 해. 한 사람이 잊은 것을 다른 사람이 읽어 줄 수 있도록.’\n\n그녀는 빈 천을 광장의 이름 기록판에 건다."};
    case Memory::Aftermath:return s.EndingPages();
    default:return {L"아직 이 기억은 발견하지 못했습니다."};
    }
}

void Campaign::Remember(Memory id){int bit=int(id);if(bit<0||bit>=int(Memory::Count))return;auto mask=std::uint32_t(1)<<bit;if(knownMemories&mask)return;knownMemories|=mask;memories.push_back(id);}
int Campaign::UnreadMemories()const{int n=0;for(auto id:memories)if(!(readMemories&(std::uint32_t(1)<<int(id))))++n;return n;}
int Campaign::LatestUnread()const{for(int i=int(memories.size())-1;i>=0;--i)if(!(readMemories&(std::uint32_t(1)<<int(memories[i]))))return i;return -1;}
bool Campaign::OpenMemories(){if(memories.empty())return false;memoryReturn=panel==Panel::Journal?Panel::Journal:Panel::None;panel=Panel::Memory;memoryIndex=LatestUnread();if(memoryIndex<0)memoryIndex=int(memories.size())-1;memoryPage=0;return true;}
void Campaign::CloseMemories(){panel=memoryReturn;memoryReturn=Panel::None;}
void Campaign::SelectMemory(int delta){if(memories.empty())return;memoryIndex=std::max(0,std::min(int(memories.size())-1,memoryIndex+delta));memoryPage=0;}
void Campaign::TurnMemory(int delta){if(memories.empty())return;auto pages=MemoryPages(memories[memoryIndex],*this);memoryPage=std::max(0,std::min(int(pages.size())-1,memoryPage+delta));}
void Campaign::ReadNext(){if(panel!=Panel::Memory||memories.empty())return;auto id=memories[memoryIndex];auto pages=MemoryPages(id,*this);if(memoryPage+1<int(pages.size()))++memoryPage;else {readMemories|=std::uint32_t(1)<<int(id);CloseMemories();}}
void Campaign::NextEnding(){if(panel!=Panel::Ending)return;if(endingPage+1<int(EndingPages().size()))++endingPage;else {readMemories|=std::uint32_t(1)<<int(Memory::Aftermath);panel=Panel::None;}}

WorldState Campaign::World()const{
    if(phase!=Finished||ending<0||ending>3)return {};
    WorldState state;state.mood=ending;state.dormantFlowers=ending==0||ending==2;state.dryFountain=state.dormantFlowers;
    state.bellSilent=ending!=1;state.freedSpirits=ending==2;return state;
}
std::vector<std::wstring> Campaign::EndingPages()const{
    switch(ending){
    case 0:return {L"당신은 종의 심장을 부쉈다. 영원하던 꽃들이 처음으로 졌고, 기억의 분수는 말라붙었다. 다시는 한 사람의 이름으로 종을 울릴 수 없었다.\n\n그러나 전쟁의 영혼과 수호자는 봉인 안에 남았다.",
        L"마법이 주던 풍요가 멎자 마라는 겨울의 식량을 나누고, 렌은 숲길 경비를 다시 세웠다. 평온을 보장해 주는 종 대신 서로를 지키는 일이 남았다.\n\n니아는 돌아오지 않는 오빠를 자기 이름으로 애도했다. 다음 희생자는 없었다."};
    case 1:return {L"당신은 제단에 자신의 이름을 올렸다. 축제의 큰 종이 울렸다. 마을은 당신을 떠올리는 기억을 잃었지만, 당신이 적어 둔 글과 지나온 자국은 남았다.\n\n꽃은 다시 피고 분수는 전처럼 빛났다.",
        L"니아는 빈 의자를 하나 더 닦았다. 왜인지는 알지 못했다. 촌장은 얇은 여행자 명부의 다음 줄을 펼쳤다.\n\n마을은 평온했고, 다음 해의 축제가 준비되었다. 이후의 탐험은 이름을 잃은 여행자가 남긴 잔상이다."};
    case 2:return {L"당신은 수호자를 묶은 서약을 풀었다. 갇힌 전쟁의 영혼들이 떠오르며, 지워졌던 얼굴을 마지막으로 비추었다.\n\n수호자도 숲 너머로 떠났다. 종은 침묵하고 분수의 마법은 멎었다. 남겨진 영혼은 없었다.",
        L"희생의 고리와 마을을 감싸던 장벽이 함께 사라졌다. 주민들은 숲 밖의 사람들과 처음으로 길과 식량을 나눌 준비를 했다.\n\n이벤은 지워진 역사를 다시 적었다. 마을은 더 이상 숨을 수 없었지만, 진실과 함께 바깥세상을 마주했다."};
    case 3:{
        std::vector<std::wstring> pages{L"꽃·별·종을 증언하는 사람들이 광장에 모였다. 이번에는 누구도 다른 사람을 대신 바치지 않았다. 각자가 고른 기억만을 자신의 이름으로 맡겼다.\n\n수호자는 원래의 서약을 되찾았다. 전쟁의 영혼은 안식을 얻고, 마을은 영원한 풍요 대신 계절의 보호를 받게 되었다."};
        std::wstring costs=L"스스로 내놓은 기억\n\n";for(int id:{Mara,Iven,Nia,Orin,Sella}){unsigned bit=id==Mara?1:id==Iven?2:id==Nia?4:id==Orin?8:16;if(!(testimonies&bit))continue;
            costs+=(id==Mara?L"마라":id==Iven?L"이벤":id==Nia?L"니아":id==Orin?L"오린":L"셀라");costs+=L" — ";costs+=PledgeCost(id);costs+=L"\n";}
        pages.push_back(costs);pages.push_back(L"꽃은 계절에 맞춰 피었고 분수에는 조용한 물길이 남았다. 잃어버린 기억은 기록과 서로의 말로 돌보아야 했다.\n\n니아가 당신의 이름을 불렀다. 사랑했던 사실을 잊지 않기 위해, 주민들은 매일 한 사람의 이름을 함께 읽기로 했다.");return pages;}
    default:return {L"아직 결말을 선택하지 않았습니다."};
    }
}
std::wstring Campaign::AftermathDialogue(int id)const{
    if(ending==1)return id==Nia?L"니아: 의자를 두 개 닦고 있었어. 누굴 기다리는지는… 모르겠네. 여행자님도 축제를 보러 왔어?":id==Mara?L"마라: 처음 보는 여행자구나. 축제에 머물려면 이름을 남겨 주겠니?":id==Smith?L"브람: 이 검을 만든 기억이 있는데 주인이 떠오르질 않아. 이름은 칼집에 새겨져 있군.":id==Orin?L"오린: 올해도 풀은 지지 않는구나. 처음 보는 손님인데, 왜 약을 챙겨 드리고 싶지?":L"주민: 올해도 꽃이 지지 않네요. 그런데 광장에는 왜 빈자리가 하나 더 생겼을까요?";
    if(ending==0)return id==Mara?L"마라: 종이 멎어도 겨울을 함께 견디겠네. 두려움을 핑계로 다른 이름을 적지는 않겠어.":id==Nia?L"니아: 엘리안. 이제 누구를 기다렸는지 알고 울 수 있어. 오빠가 있었던 자리를 지우지 않을 거야.":id==Iven?L"이벤: 분수 밑에는 아직 영혼들이 남아 있어. 새 희생을 끊은 것과 그들을 해방한 것은 다른 일이네.":id==Ren?L"렌: 장벽의 힘이 약해졌어. 이번 겨울부터는 우리가 직접 길을 지킬 거야.":id==Smith?L"브람: 겨울을 날 농기구와 울타리가 필요하겠군. 검도 고쳐 줄 테니 무리하지 말게.":id==Orin?L"오린: 풀이 처음 시들었어. 다음 봄에 다시 심으면 돼. 다음 사람을 바칠 필요는 없어.":L"주민: 꽃은 졌지만 서로의 이름은 남았어요. 올겨울 식량을 함께 세고 있어요.";
    if(ending==2)return id==Mara?L"마라: 떠나는 영혼들의 얼굴을 보았네. 이제 장벽 뒤에 숨어 그들의 이름을 숨길 수 없겠지.":id==Nia?L"니아: 오빠 얼굴을 마지막으로 보았어. 돌아온다고 거짓말하지 않고 인사해 줬어. 이제 놓아줄 수 있어.":id==Iven?L"이벤: 봉인에 남은 영혼은 없어. 장벽도 사라졌지만, 지워진 역사를 바깥 사람들과 함께 기록할 걸세.":id==Ren?L"렌: 마을 밖 사람들을 막던 문을 열었어. 앞으로는 서로 길을 지켜 주면 돼.":id==Smith?L"브람: 바깥 마을과 수레를 주고받기로 했어. 문을 연 뒤에야 필요한 게 더 잘 보이더군.":id==Orin?L"오린: 마법의 물은 멎었지만 호수의 물은 남아 있어. 약초를 함께 키울 이웃을 찾고 있네.":L"주민: 별이 조금 줄었네요. 갇혀 있던 사람들이 집으로 돌아간 자리래요.";
    if(ending==3){
        if(id==Mara)return L"마라: 어머니의 얼굴은 떠오르지 않네. 사랑했다는 사실은 적어 두었어. 이번 대가는 내 뜻으로 골랐네.";
        if(id==Iven)return L"이벤: 스승과 처음 글을 읽던 날을 잊었네. 그래도 글은 읽을 수 있지. 다른 사람의 첫 기억을 기록해 줄 걸세.";
        if(id==Nia)return (testimonies&4)?L"니아: 오빠 이름과 리본은 기억해. 웃음소리는 이제 떠오르지 않아. 그래도 네가 내 이름을 불러 주면, 내가 혼자가 아니라는 건 알아.":L"니아: 오빠 웃음소리를 기억해. 자기 기억을 내놓은 사람들에게 내가 들었던 이야기를 읽어 줄 거야.";
        if(id==Orin)return (testimonies&8)?L"오린: 딸과 심은 풀의 첫 향은 떠오르지 않네. 날짜와 이름은 씨앗 주머니에 남겨 두었지. 약 달이는 법은 잊지 않았으니 걱정 말게.":L"오린: 내 기억을 내놓지는 못했지만, 그들이 잊은 날을 함께 기록하고 약초를 돌보겠네.";
        if(id==Sella)return (testimonies&16)?L"셀라: 어머니의 첫 자장가는 잊었어. 남겨 둔 가사에 새 곡을 붙이고 있어. 이번에는 모두 함께 부를 거야.":L"셀라: 기억을 맡긴 사람들의 이름을 천에 수놓았어. 그들이 잊은 것을 우리가 읽어 주면 돼.";
        return L"주민: 이제 매일 저녁 한 사람의 이름을 함께 읽어요. 잊은 기억은 있어도, 혼자 사라지는 사람은 없어요.";
    }
    return L"";
}

void NarrativeSelfTest(){
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Narrative regression");};
    Campaign c;c.Reset();c.Remember(Memory::EveningBell);c.Remember(Memory::EveningBell);require(c.memories.size()==1&&c.UnreadMemories()==1);
    c.panel=Panel::Journal;require(c.OpenMemories());auto pages=MemoryPages(Memory::EveningBell,c);require(pages.size()==3);
    for(size_t i=0;i<pages.size();++i)c.ReadNext();require(c.panel==Panel::Journal&&c.UnreadMemories()==0);
    for(int i=0;i<int(Memory::Count);++i)require(!MemoryPages(Memory(i),c).empty()&&MemoryTitle(Memory(i))[0]);
    for(int ending=0;ending<4;++ending){c.phase=Decision;c.panel=Panel::EndingChoice;c.support=3;c.testimonies=3|8;require(c.Choose(ending));
        auto state=c.World();require(state.mood==ending&&state.dryFountain==(ending==0||ending==2)&&state.freedSpirits==(ending==2));
        require(c.EndingPages().size()>=2);for(int id:{Mara,Iven,Nia,Orin,Sella,Smith,Ren})require(!c.AftermathDialogue(id).empty());
        if(ending==3){auto text=c.EndingText();require(text.find(PledgeCost(Orin))!=std::wstring::npos&&text.find(PledgeCost(Nia))==std::wstring::npos);}
        auto consent=c.testimonies;c.Talk(Nia);require(c.testimonies==consent);c.Talk(Smith);require(c.panel==Panel::Blacksmith&&!c.panelMessage.empty());c.Talk(Orin);require(c.panel==Panel::Herbalist&&!c.panelMessage.empty());c.panel=Panel::Ending;
        int guard=10;while(c.panel==Panel::Ending&&guard--)c.NextEnding();require(c.panel==Panel::None&&(c.readMemories&(std::uint32_t(1)<<int(Memory::Aftermath)))!=0);
    }
    c.Reset();require(c.memories.empty()&&c.knownMemories==0&&c.World().mood==-1);
    std::cout<<"NARRATIVE_SELFTEST PASS: persistent/deduplicated memories, pages/read marks, voluntary specific costs, four world states, distinct aftermath, reset\n";
}
}
