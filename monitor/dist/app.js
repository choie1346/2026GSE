'use strict';
const $ = id => document.getElementById(id);
const labels = {normal:'정상',warning:'주의',danger:'위험',offline:'오프라인',idle:'대기',moving:'이동',working:'근무',talking:'대화 중',combat:'전투',dead:'사망',title:'시작 화면',playing:'플레이 중',paused:'일시 정지',ending:'엔딩 이후',sealed:'비활성',casting:'예고 공격',defeated:'처치 완료'};
const panelLabels = {none:'창 없음',stats:'능력치',inventory:'소지품','sound-settings':'소리 설정',blacksmith:'대장간',herbalist:'약초 상점','lake-puzzle':'호수 퍼즐','temple-puzzle':'예배당 퍼즐','ending-choice':'엔딩 선택',ending:'엔딩 열람',journal:'퀘스트 기록',memory:'기억 기록'};
let data = {worlds:[],serverTime:0,staleAfterSeconds:10};
let busy = false;
let failed = false;
function el(tag, text, className) {
  const node = document.createElement(tag);
  if (text !== undefined) node.textContent = text;
  if (className) node.className = className;
  return node;
}
function badge(state) { return el('span', labels[state] || state, 'badge ' + state); }
function progress(value, maximum, label, wide=false) {
  const bar=el('progress');bar.max=maximum;bar.value=value;bar.setAttribute('aria-label',label);
  if(wide)bar.className='wide-progress';return bar;
}
function metrics(items) {
  const list=el('dl',undefined,'metric-grid');
  for(const [label,value] of items){const item=el('div');item.append(el('dt',label),el('dd',value));list.append(item);}
  return list;
}
function diagnostic(title) {const card=el('section',undefined,'diagnostic');card.append(el('h2',title));return card;}
function renderGame(world,stale) {
  const session=el('article',undefined,'session'+(stale?' stale':''));session.dataset.worldId=world.worldId;
  const head=el('div',undefined,'session-head'),identity=el('div'),pills=el('div',undefined,'status-pills');
  identity.append(el('h2',world.name),el('small',world.worldId,'muted'));
  const age=Math.max(0,data.serverTime-world.receivedAt);
  pills.append(el('span',stale?'수신 지연 · 마지막 상태':age.toFixed(1)+'초 전 수신',stale?'badge danger':'badge normal'));
  head.append(identity,pills);session.append(head);
  if(!world.game){session.append(el('p','NPC 정보만 수신했습니다. 최신 게임 실행 파일로 시작하면 플레이어·퀘스트·기억·보스 상태도 표시됩니다.','legacy muted'));$('gameStatus').append(session);return;}
  const g=world.game,p=g.player,c=g.campaign,r=g.records,e=g.ending;
  pills.append(badge(g.mode));if(g.paused)pills.append(el('span','시뮬레이션 정지','badge paused'));
  pills.append(el('span',panelLabels[g.panel]||g.panel,'badge'));
  const columns=el('div',undefined,'diagnostics'),player=diagnostic('플레이어 · 성능'),quest=diagnostic('진행 중인 여정'),records=diagnostic('기억 · 동의 · 결말');
  player.append(el('h3',p.location),progress(p.hp,p.maxHp,'플레이어 체력',true),el('div',p.hp+' / '+p.maxHp+' HP','health'));
  player.append(metrics([['레벨',p.level],['골드',p.gold.toLocaleString('ko-KR')+' G'],['구간 평균 FPS',g.performance.fps>0?g.performance.fps.toFixed(1):'측정 중'],['경험치',p.level>=20?'최고 레벨':p.xp+' / '+p.nextLevelXp],['회복약',p.potions+'병'],['기억 조각',p.shards+'개']]));
  player.append(el('p','장비: '+(['미장착','수련검','달빛강철검'][p.weapon])+' · '+(p.running?'달리는 중':p.moving?'이동 중':'정지')));
  player.append(el('p','위치 '+p.x.toFixed(1)+', '+p.y.toFixed(1)+' · '+g.performance.drawCalls+' draw calls · '+g.performance.frames.toLocaleString('ko-KR')+'프레임','muted small'));
  player.append(el('p',!g.audio.available?'오디오 비활성':g.audio.muted?'전체 음소거':'음악 '+Math.round(g.audio.music*100)+'% · 효과음 '+Math.round(g.audio.effects*100)+'%','muted small'));
  quest.append(el('p',c.chapter,'muted'),el('h3',c.quest+' / '+c.totalQuests+' · '+c.title));
  quest.append(progress(e.choice>=0?c.totalQuests:c.quest-1,c.totalQuests,'완료한 퀘스트',true));
  const tasks=el('ul',undefined,'tasks');
  for(const task of c.tasks){const done=task.value>=task.total;tasks.append(el('li',(done?'✓ ':'○ ')+task.text+(task.total>1?'  '+task.value+' / '+task.total:''),done?'complete':''));}
  quest.append(tasks,el('p',c.objective,'muted'),el('p','스토리 단계 '+c.phase,'small muted'));
  records.append(metrics([['발견한 기억',r.discovered+'종'],['읽지 않은 기억',r.unread+'종'],['주민 동의',e.support+' / '+e.required+'명']]));
  records.append(el('p',r.discovered?'최근 기록: '+r.latest:'아직 발견한 기억이 없습니다.'));
  if(r.reading)records.append(el('p','열람 중: '+r.reading+' · '+r.page+' / '+r.pages+'쪽','reading highlight'));
  records.append(el('p',e.choice<0?'결말 미선택':e.title,'highlight'));
  if(e.choice>=0){const w=e.world;records.append(el('p',(w.dryFountain?'마른 분수':'흐르는 분수')+' · '+(w.dormantFlowers?'꽃 휴면':e.choice===3?'계절의 꽃':'꽃 유지')+' · '+(w.bellSilent?'종 침묵':'종 울림')+' · '+(w.freedSpirits?'영혼 해방':e.choice===3?'원래의 서약':'영혼 봉인'),'small'));}
  if(e.pledges.length){records.append(el('p',e.choice===3?'실제로 맡긴 기억':'나눔의 길에 동의한 기억','small muted'));const list=el('ul',undefined,'pledges');for(const pledge of e.pledges)list.append(el('li',pledge.name+' · '+pledge.memory));records.append(list);}
  columns.append(player,quest,records);session.append(columns);
  const combatHead=el('div',undefined,'combat-head');combatHead.append(el('h2','전투 · 보스 상태'),el('span','누적 처치 '+g.combat.kills,'muted'));session.append(combatHead);
  const species=el('div',undefined,'species');for(const item of g.combat.species)species.append(el('span',item.name+' '+item.alive,'badge'+(item.alive?' normal':'')));session.append(species);
  const wrapper=el('div',undefined,'table-wrap'),table=el('table',undefined,'boss-table'),thead=el('thead'),tr=el('tr');
  for(const title of ['보스','상태','체력','단계','위치','현재 패턴'])tr.append(el('th',title));thead.append(tr);table.append(thead);
  const tbody=el('tbody');
  for(const boss of g.combat.bosses){const row=el('tr'),state=el('td'),hp=el('td',undefined,'health');state.append(badge(boss.state));hp.append(progress(boss.hp,boss.maxHp,boss.name+' 체력'),document.createTextNode(boss.hp+' / '+boss.maxHp));
    row.append(el('td',boss.name),state,hp,el('td',boss.stage+'단계'),el('td',boss.x.toFixed(1)+', '+boss.y.toFixed(1)),el('td',boss.pattern||'—'));tbody.append(row);}
  if(!g.combat.bosses.length){const row=el('tr'),cell=el('td','등록된 보스가 없습니다.','muted');cell.colSpan=6;row.append(cell);tbody.append(row);}
  table.append(tbody);wrapper.append(table);session.append(wrapper);$('gameStatus').append(session);
}
function render() {
  const selected = $('world').value;
  const options = [new Option('전체 월드', ''), ...data.worlds.map(w => new Option(w.name, w.worldId))];
  // Keep an open world selector stable during the one-second refresh.
  if (options.length !== $('world').options.length || options.some((option,i) => option.value !== $('world').options[i].value || option.text !== $('world').options[i].text)) $('world').replaceChildren(...options);
  $('world').value = data.worlds.some(w => w.worldId === selected) ? selected : '';
  const worlds = data.worlds.filter(w => !$('world').value || w.worldId === $('world').value);
  let villages = 0, npcs = 0, monsters = 0, shown = 0, staleCount = 0;
  const query = $('search').value.toLocaleLowerCase();
  $('villages').replaceChildren(); $('npcs').replaceChildren();$('gameStatus').replaceChildren();
  for (const world of worlds) {
    const stale = failed || data.serverTime - world.receivedAt > data.staleAfterSeconds;
    if (stale) staleCount++;
    renderGame(world,stale);
    for (const village of world.villages) {
      villages++; npcs += village.npcs.length; monsters += village.monsterCount;
      const card = el('article', undefined, 'card');
      const head = el('div', undefined, 'card-head');
      head.append(el('h2', village.name), badge(village.status));
      const counts = el('div', undefined, 'counts');
      for (const [count, label] of [[village.npcs.length,'NPC'], [village.monsterCount,'몹']]) {
        const item = el('div'); item.append(el('strong', count),el('span', label)); counts.append(item);
      }
      card.append(head,el('p', world.name + ' / ' + village.id),counts,el('div', stale ? '● 수신 지연 · 마지막 상태' : '● 최신 수신 상태', stale ? 'error' : 'muted'));
      if (typeof village.active === 'boolean') card.append(el('p',village.active ? '▶ 현재 플레이 지역' : 'Ⅱ 비활성 지역 · 상태 보존'));
      $('villages').append(card);
      for (const npc of village.npcs) {
        if ($('state').value && npc.state !== $('state').value) continue;
        if (query && !(npc.name + ' ' + npc.id).toLocaleLowerCase().includes(query)) continue;
        shown++;
        const row = el('tr'), identity = el('td');
        identity.append(el('div', npc.name),el('small',npc.id,'muted'));
        const state = el('td'); state.append(badge(npc.state));
        const health = el('td');
        if (npc.hp === null) health.textContent = '해당 없음';
        else {
          const bar = el('progress');
          bar.max = npc.maxHp; bar.value = npc.hp; bar.setAttribute('aria-label',npc.name + ' 체력');
          health.append(bar,document.createTextNode(npc.hp + ' / ' + npc.maxHp));
        }
        const position = Number.isFinite(npc.x) && Number.isFinite(npc.y) ? npc.x.toFixed(1) + ', ' + npc.y.toFixed(1) : '—';
        row.append(identity,el('td',world.name),el('td',village.name),state,health,el('td',position),el('td',npc.talks ?? '—'),el('td',stale ? '지연' : '최신',stale ? 'error' : 'muted'));
        $('npcs').append(row);
      }
    }
  }
  $('worldCount').textContent = worlds.length; $('villageCount').textContent = villages;
  $('npcCount').textContent = npcs; $('monsterCount').textContent = monsters;
  $('rowsCount').textContent = shown + '명 표시';
  if (!worlds.length) $('gameStatus').append(el('div','수신된 게임이 없습니다. StartGameMonitor.cmd로 게임과 모니터를 함께 실행하세요.','empty'));
  if (!villages) $('villages').append(el('div', '수신된 지역이 없습니다.', 'empty'));
  if (!shown) {const row = el('tr'), cell = el('td','표시할 NPC가 없습니다.','muted');cell.colSpan=8;row.append(cell);$('npcs').append(row);}
  $('notice').textContent = failed ? '서버에 연결할 수 없습니다. 마지막 수신값을 표시합니다.' : staleCount ? staleCount + '개 월드의 수신이 지연되고 있습니다. 합계는 마지막 수신값입니다.' : '월드를 선택하면 해당 월드의 합계가 표시됩니다. NPC 검색·상태 필터는 상세 목록에 적용됩니다.';
  $('notice').className = failed || staleCount ? 'error' : 'muted';
}
async function refresh() {
  if (busy) return;
  busy = true;
  try {
    const response = await fetch('/api/state', {cache:'no-store',signal:AbortSignal.timeout(3000)});
    if (!response.ok) throw new Error('HTTP ' + response.status);
    data = await response.json(); failed = false;
    $('connection').textContent = '● 로컬 서버 연결됨';
    const latest = Math.max(0,...data.worlds.map(w=>w.receivedAt));
    $('updated').textContent = latest ? '마지막 수신 ' + new Date(latest*1000).toLocaleTimeString('ko-KR') : 'JSON 수신 대기';
  } catch (_) {failed = true; $('connection').textContent = '● 연결 끊김';}
  finally {busy=false;render();}
}
['world','search','state'].forEach(id => $(id).addEventListener('input',render));
$('refresh').addEventListener('click',refresh);
refresh(); setInterval(refresh,1000);
