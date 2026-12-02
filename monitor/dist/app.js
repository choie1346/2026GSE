'use strict';
const $ = id => document.getElementById(id);
const labels = {normal:'정상',warning:'주의',danger:'위험',offline:'오프라인',idle:'대기',moving:'이동',working:'작업',talking:'대화 중',combat:'전투',dead:'사망'};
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
function render() {
  const selected = $('world').value;
  $('world').replaceChildren(new Option('전체 월드', ''), ...data.worlds.map(w => new Option(w.name, w.worldId)));
  $('world').value = data.worlds.some(w => w.worldId === selected) ? selected : '';
  const worlds = data.worlds.filter(w => !$('world').value || w.worldId === $('world').value);
  let villages = 0, npcs = 0, monsters = 0, shown = 0, staleCount = 0;
  const query = $('search').value.toLocaleLowerCase();
  $('villages').replaceChildren(); $('npcs').replaceChildren();
  for (const world of worlds) {
    const stale = failed || data.serverTime - world.receivedAt > data.staleAfterSeconds;
    if (stale) staleCount++;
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
  if (!villages) $('villages').append(el('div', '수신된 마을이 없습니다. 게임 또는 데모 송신기를 연결해 주세요.', 'empty'));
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
