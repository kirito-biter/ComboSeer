/* ComboSeer front-end: config room / battle room / replay room */
'use strict';

const $ = (s, el) => (el || document).querySelector(s);
const $$ = (s, el) => Array.from((el || document).querySelectorAll(s));
const esc = (s) => String(s == null ? '' : s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const clone = (o) => JSON.parse(JSON.stringify(o));

const CMD_SKILL = 1, CMD_MED = 2, CMD_PET = 3;
const ACT_PET = 0, ACT_SKILL = 1, ACT_MED = 2, ACT_NONE = 3;

const S = {
  boot: null, pets: [], petById: {}, natures: [], traits: [], titles: [], suits: [], gems: [], statuses: [],
  skillStones: [], resistRules: { control: [], uncontrol: [] },
  teams: { A: [], B: [] }, teamSettings: { A: {}, B: {} }, activeTeam: 'A', selSlot: 0,
  customPets: {}, savedTeams: [], selPreset: '', limits: { teamSlots: 12, savedTeams: 50, engineParty: 6 },
  draft: null, draftOpts: null, draftToken: 0,
  setup: { mode: 'human', sub: 'auto', side1Team: 'A', side2Team: 'B', strat1: 'normal', strat2: 'normal' },
  validation: null, bp: null, bpCtx: null, bpEdit: false, bpEditTarget: null,
  live: null, replay: null, history: [],
  timer: null, speed: 1, logAutoScroll: true,
};

function toast(msg, type) {
  const el = document.createElement('div');
  el.className = 'toast ' + (type || '');
  el.textContent = msg;
  $('#toast-wrap').appendChild(el);
  setTimeout(() => { el.style.opacity = '0'; el.style.transition = '.3s'; setTimeout(() => el.remove(), 320); }, type === 'err' ? 5200 : 3000);
}
function loading(on, text) {
  const m = $('#loading-mask');
  if (text) $('#loading-text').textContent = text;
  m.classList.toggle('show', !!on);
}
async function call(name, ...args) {
  try {
    if (!window.pywebview || !window.pywebview.api || !window.pywebview.api[name]) throw new Error('后端接口不可用：' + name);
    const res = await window.pywebview.api[name](...args);
    return typeof res === 'string' ? JSON.parse(res) : res;
  } catch (e) {
    return { error: String(e && e.message ? e.message : e) };
  }
}
function portrait(id) { return `assets/portraits/${id}.webp`; }
function petName(id) { return (S.petById[id] || {}).name || ('#' + id); }
function sideName(p) { return p === 0 ? '蓝方' : '红方'; }
function statName(i) { return ['攻击', '特攻', '防御', '特防', '速度', '命中'][i] || ('能力' + i); }
function statusLabel(id) {
  const hit = (S.statuses || []).find(x => (Array.isArray(x) && +x[0] === +id) || (x && +x.id === +id));
  if (!hit) return '异常#' + id;
  return Array.isArray(hit) ? hit[1] : (hit.name || ('异常#' + id));
}
function isControlStatus(id) {
  const pool = (typeof resistPool === 'function' && resistPool('control')) || [];
  if (pool.length) return pool.some(x => +x.id === +id);
  return [0, 6, 7, 8, 9, 15, 19, 22, 23, 27, 39, 40, 41].includes(+id);
}

/* ================= init ================= */
let booted = false;
async function init() {
  if (booted) return; booted = true;
  loading(true, '正在载入图鉴与规则数据…');
  const b = await call('bootstrap');
  if (b.error) { loading(false); toast('初始化失败：' + b.error, 'err'); return; }
  S.boot = b;
  S.pets = b.pets || []; S.petById = {}; S.pets.forEach(p => S.petById[p.id] = p);
  S.natures = b.natures || []; S.traits = b.traits || []; S.titles = b.titles || []; S.suits = b.suits || [];
  S.gems = b.gems || []; S.statuses = b.statuses || [];
  S.skillStones = b.skillStones || [];
  S.resistRules = b.resistRules || { control: [], uncontrol: [] };
  S.limits = Object.assign({ teamSlots: 12, savedTeams: 50, engineParty: 6 }, b.limits || {});
  const lib = b.library || {};
  S.teams.A = (lib.teams || {}).A || [];
  S.teams.B = (lib.teams || {}).B || [];
  S.teamSettings = Object.assign({ A: Object.assign({}, b.teamDefaults || { title_id: 595, suit_id: 447 }),
    B: Object.assign({}, b.teamDefaults || { title_id: 595, suit_id: 447 }) }, lib.team_settings || {});
  S.customPets = lib.custom_pets || {};
  S.savedTeams = lib.saved_teams || [];
  S.selPreset = S.savedTeams.length ? S.savedTeams[0].id : '';
  if (!S.teams.A.length || !S.teams.B.length) await seedTeams();
  $('#foot-roster').textContent = `注册精灵 ${b.rosterCount} 只`;
  $('#roster-count-label').textContent = `${b.rosterCount} 只`;
  buildTypeFilter();
  bindChrome();
  renderRoster();
  renderConfig();
  renderBattle();
  refreshHistory();
  loading(false);
}
async function seedTeams() {
  // 首次启动为双方各放 12 只默认配置（满足竞技模式 12 携带 → ban 3 → 选 6 的 BP 规则）。
  const pick = (ids) => ids.filter(id => S.petById[id]);
  const sampleA = pick([3056, 4766, 3711, 2987, 4765, 4946, 5000, 3986, 4586, 3550, 4676, 4762]);
  const sampleB = pick([4766, 3056, 3711, 4947, 4942, 4995, 4800, 4468, 4421, 3613, 4004, 4706]);
  async function recommend(id) {
    if (S.customPets && S.customPets[String(id)]) return clone(S.customPets[String(id)]);
    const r = await call('get_pet_options', id);
    return r.recommended || r.error;
  }
  if (!S.teams.A.length) {
    for (const id of sampleA) { const c = await recommend(id); if (c && c.pet_id) S.teams.A.push(c); }
  }
  if (!S.teams.B.length) {
    for (const id of sampleB) { const c = await recommend(id); if (c && c.pet_id) S.teams.B.push(c); }
  }
  persist();
}
function persist() {
  call('save_library', { teams: S.teams, team_settings: S.teamSettings });
}
function buildTypeFilter() {
  const types = [...new Set(S.pets.flatMap(p => p.typeNames || []))];
  const sel = $('#type-filter');
  sel.innerHTML = `<option value="">全部属性</option>` + types.map(t => `<option value="${esc(t)}">${esc(t)}</option>`).join('');
}
function bindChrome() {
  $('#nav').addEventListener('click', e => {
    const btn = e.target.closest('.nav-btn'); if (!btn) return;
    switchView(btn.dataset.view);
  });
  $('#pet-search').addEventListener('input', renderRoster);
  $('#type-filter').addEventListener('change', renderRoster);
  $$('.team-tab').forEach(b => b.addEventListener('click', () => {
    S.activeTeam = b.dataset.team; S.selSlot = 0; renderConfig();
  }));
}
function switchView(v) {
  $$('.nav-btn').forEach(b => b.classList.toggle('active', b.dataset.view === v));
  $$('.view').forEach(el => el.classList.toggle('active', el.id === 'view-' + v));
  const titles = { config: ['配置室', '构建阵容、校验合法配置'], battle: ['对战', '人机对战 · AI 对弈 · 手动沙盘'], replay: ['复盘', '逐回合查看伤害、技能与击倒事件'] };
  $('#top-title').textContent = titles[v][0]; $('#top-sub').textContent = titles[v][1];
  const acts = $('#top-actions');
  if (v === 'config') acts.innerHTML = `<button class="btn btn-sm" onclick="UI.recommendCurrent()">一键推荐当前槽</button><button class="btn btn-sm btn-primary" onclick="UI.saveConfigNow()">保存配置</button>`;
  else if (v === 'battle') acts.innerHTML = S.live ? `<button class="btn btn-sm" onclick="UI.backToSetup()">返回设置</button>` : '';
  else { acts.innerHTML = `<button class="btn btn-sm" onclick="UI.reloadHistory()">刷新记录</button>`; refreshHistory(); }
  if (v === 'config') renderConfig();
  if (v === 'battle') renderBattle();
  if (v === 'replay') renderReplay();
}

/* ================= config room ================= */
function renderConfig() {
  $$('.team-tab').forEach(b => b.classList.toggle('active', b.dataset.team === S.activeTeam));
  renderRoster();
  renderTeamMeta();
  renderTeamSlots();
  renderTeamPresets();
  renderEditor();
}
function renderTeamMeta() {
  const el = $('#team-meta'); if (!el) return;
  const ts = S.teamSettings[S.activeTeam] || {};
  const titleOpts = S.titles.map(t => `<option value="${t.id}" ${t.id === ts.title_id ? 'selected' : ''}>${esc(t.name)}</option>`).join('');
  const suitOpts = S.suits.map(t => `<option value="${t.id}" ${t.id === ts.suit_id ? 'selected' : ''}>${esc(t.name)}</option>`).join('');
  el.innerHTML = `<div class="tm-row">
    <label class="field">队伍称号<select onchange="UI.setTeamSetting('title_id', this.value)">${titleOpts}</select></label>
    <label class="field">队伍套装<select onchange="UI.setTeamSetting('suit_id', this.value)">${suitOpts}</select></label>
  </div>`;
}
function renderTeamPresets() {
  const el = $('#team-presets'); if (!el) return;
  const opts = S.savedTeams.length
    ? S.savedTeams.map(x => `<option value="${esc(x.id)}" ${x.id === S.selPreset ? 'selected' : ''}>${esc(x.name)}（${(x.pets || []).length}只）</option>`).join('')
    : `<option value="">暂无已保存阵容</option>`;
  el.innerHTML = `<div class="tp-title"><span>客制化阵容预设</span><span>${S.savedTeams.length} / ${S.limits.savedTeams}</span></div>
    <div class="tp-row">
      <input type="text" id="preset-name" placeholder="阵容名称…" maxlength="24">
      <button class="btn btn-sm btn-primary" onclick="UI.saveTeamPreset()">保存</button>
    </div>
    <div class="tp-row">
      <select id="preset-select" onchange="UI.setPreset(this.value)">${opts}</select>
    </div>
    <div class="tp-actions">
      <button class="btn btn-sm" onclick="UI.loadTeamPreset(S.selPreset)" ${S.savedTeams.length ? '' : 'disabled'}>载入</button>
      <button class="btn btn-sm btn-danger" onclick="UI.deleteTeamPreset(S.selPreset)" ${S.savedTeams.length ? '' : 'disabled'}>删除</button>
    </div>`;
}
function renderRoster() {
  const q = ($('#pet-search').value || '').trim().toLowerCase();
  const tf = $('#type-filter').value;
  const team = S.teams[S.activeTeam] || [];
  const teamIds = new Set(team.map(c => c.pet_id));
  S.rosterView = S.pets.filter(p => {
    if (q && !(String(p.id).includes(q) || p.name.toLowerCase().includes(q))) return false;
    if (tf && !(p.typeNames || []).includes(tf)) return false;
    return true;
  });
  $('#roster-grid').innerHTML = S.rosterView.map(p => `
    <div class="pet-card ${teamIds.has(p.id) ? 'in-team' : ''}" onclick="UI.addPet(${p.id})" title="${esc(p.name)}">
      <img src="${portrait(p.id)}" loading="lazy" alt="${esc(p.name)}">
      <div class="pc-name">${esc(p.name)}</div>
      <div class="pc-sub">#${p.id} · ${esc((p.typeNames || []).join('/'))}</div>
    </div>`).join('') || `<div class="empty-editor" style="grid-column:1/-1;padding:40px 10px">没有匹配的精灵</div>`;
}
function renderTeamSlots() {
  const team = S.teams[S.activeTeam] || [];
  const total = S.limits.teamSlots || 12;
  let html = '';
  for (let i = 0; i < total; i++) {
    const c = team[i];
    if (!c) {
      html += `<div class="team-slot empty" onclick="UI.selectSlot(${i})">＋ 空位 ${i + 1}</div>`;
    } else {
      const skills = (c.skills || []).filter(Boolean).length;
      const gemN = (c.gems || []).filter(Boolean).length;
      html += `<div class="team-slot ${S.selSlot === i ? 'active' : ''}" onclick="UI.selectSlot(${i})">
        <img src="${portrait(c.pet_id)}" alt="">
        <div class="grow"><div class="ts-name">${esc(c.name || petName(c.pet_id))}</div>
          <div class="ts-meta">天赋 ${c.iv} · ${skills} 技能${c.skill_stone ? '+石' : ''} · ${gemN} 宝石<br>${esc(((S.petById[c.pet_id] || {}).typeNames || []).join('/'))}</div></div>
        <button class="ts-x" onclick="event.stopPropagation();UI.removePet(${i})" title="移出阵容">×</button>
      </div>`;
    }
  }
  $('#team-slots').innerHTML = html;
}
async function selectSlot(i) {
  S.selSlot = i; renderTeamSlots(); renderEditor();
}
async function addPet(id) {
  const team = S.teams[S.activeTeam];
  const maxSlots = S.limits.teamSlots || 12;
  const existingIdx = team.findIndex(c => c.pet_id === id);
  if (existingIdx >= 0) { S.selSlot = existingIdx; renderConfig(); return; }
  let idx = S.selSlot;
  if (idx >= maxSlots) idx = team.length;
  if (!team[idx] && team.length >= maxSlots) idx = maxSlots - 1;
  let cfg = S.customPets && S.customPets[String(id)] ? clone(S.customPets[String(id)]) : null;
  let opt = null;
  if (!cfg) {
    loading(true, '正在生成默认配置…');
    opt = await call('get_pet_options', id);
    loading(false);
    if (opt.error) { toast(opt.error, 'err'); return; }
    cfg = opt.recommended;
  }
  if (!cfg || cfg.error || !cfg.pet_id) { toast((cfg && cfg.error) || '配置生成失败', 'err'); return; }
  team[idx] = cfg;
  // 添加后自动跳到后面的第一个空位，便于连续添加。
  let nextSlot = -1;
  for (let k = idx + 1; k < maxSlots; k++) {
    if (!team[k]) { nextSlot = k; break; }
  }
  S.selSlot = nextSlot >= 0 ? nextSlot : idx;
  persist(); renderConfig();
  requestAnimationFrame(() => {
    const el = document.querySelectorAll('#team-slots .team-slot')[S.selSlot];
    if (el && el.scrollIntoView) el.scrollIntoView({ block: 'nearest' });
  });
  const jumpTip = nextSlot >= 0 ? `，已跳到空位 ${nextSlot + 1}` : '';
  toast(`已加入 ${cfg.name || petName(id)}${S.customPets && S.customPets[String(id)] ? '（使用已保存客制配置）' : '，可继续调整配置'}${jumpTip}`, 'ok');
}
function removePet(i) {
  S.teams[S.activeTeam].splice(i, 1);
  if (S.selSlot >= S.teams[S.activeTeam].length) S.selSlot = Math.max(0, S.teams[S.activeTeam].length - 1);
  persist(); renderConfig();
}
async function renderEditor() {
  const cfg = (S.teams[S.activeTeam] || [])[S.selSlot];
  const body = $('#editor-body');
  if (!cfg) {
    $('#editor-sub').textContent = '';
    body.innerHTML = `<div class="empty-editor">从左侧选择一只精灵加入阵容<br>即可在这里配置技能、刻印、宝石与抗性</div>`;
    return;
  }
  const token = ++S.draftToken;
  body.innerHTML = `<div class="empty-editor">读取配置项…</div>`;
  const opt = await call('get_pet_options', cfg.pet_id, !!cfg.oracle_on);
  if (token !== S.draftToken) return;
  if (opt.error) { body.innerHTML = `<div class="empty-editor">${esc(opt.error)}</div>`; return; }
  S.draft = clone(cfg); S.draftOpts = opt;
  $('#editor-sub').textContent = `#${cfg.pet_id}`;
  renderEditorBody();
}
function moveOptions(filter, selected) {
  const list = (S.draftOpts.moves || []).filter(filter);
  return list.map(m => {
    const kind = m.category === 4 ? '属性' : `${m.power || '—'}威`;
    const pr = m.priority > 0 ? ` · 先制+${m.priority}` : '';
    return `<option value="${m.id}" ${m.id === selected ? 'selected' : ''}>${esc(m.name)} · ${kind}${pr}${m.typeName ? ' · ' + esc(m.typeName) : ''}</option>`;
  }).join('');
}
function resistRulesCfg() {
  return S.resistRules || { base: 5, rawMax: 50, panelMax: 55, budget: 200, fullBonus: 5, costTable: [], control: [], uncontrol: [], controlPool: [], uncontrolPool: [] };
}
function resistPool(kind) {
  return (resistRulesCfg()[kind + 'Pool'] || []);
}
function resistStatusName(kind, id) {
  const hit = resistPool(kind).find(x => +x.id === +id);
  if (hit) return hit.name;
  const st = (S.statuses || []).find(x => +x[0] === +id);
  return st ? st[1] : `状态${id}`;
}
function resistPairs(kind) {
  const R = resistRulesCfg();
  const rules = R[kind] || [];
  const cur = ((S.draft && S.draft.resist) || {})[kind] || [];
  const out = [];
  for (let i = 0; i < 3; i++) {
    const ex = Array.isArray(cur[i]) && cur[i].length === 2 ? cur[i] : null;
    const r = rules[i] || { id: 0, value: R.base || 5 };
    out.push(ex ? [+ex[0], +ex[1]] : [+r.id, +r.value]);
  }
  return out;
}
function resistOptions(kind, slot, curId) {
  const pairs = resistPairs(kind);
  const used = new Set(pairs.filter((_, idx) => idx !== slot).map(p => +p[0]));
  return resistPool(kind).map(x =>
    `<option value="${x.id}" ${+x.id === +curId ? 'selected' : ''} ${used.has(+x.id) ? 'disabled' : ''}>${esc(x.name)}</option>`
  ).join('');
}
function renderEditorBody() {
  const d = S.draft, o = S.draftOpts;
  if (!d || !o) return;
  const body = $('#editor-body');
  const natures = S.natures.map(n => `<option value="${n.id}" ${n.id === d.nature_id ? 'selected' : ''}>${esc(n.name)}</option>`).join('');
  const traits = S.traits.map(t => `<option value="${t.id}" ${t.id === d.trait_id ? 'selected' : ''}>${esc(t.name)}</option>`).join('');
  const st = d.skill_stone || null;
  const stoneOpts = `<option value="">不携带技能石</option>` + S.skillStones.map(x =>
    `<option value="${x.id}" ${st && st.stone_id === x.id ? 'selected' : ''}>${esc(x.name)} · ${x.power}威</option>`).join('');
  const stoneSlotOpts = [0, 1, 2, 3].map(i => `<option value="${i}" ${st && st.replace_slot === i ? 'selected' : ''}>替换第 ${i + 1} 槽</option>`).join('');
  const fifthList = (o.moves || []).filter(m => (m.sources || []).includes('fifth'));
  const skillPool = (slot) => slot < 4
    ? (m => (m.sources.includes('learnable')) || (d.oracle_on && m.sources.includes('oracle')))
    : (m => m.sources.includes('fifth'));
  let skillsHtml = '';
  for (let i = 0; i < 5; i++) {
    const cur = (d.skills || [])[i] || 0;
    if (i < 4 && st && st.replace_slot === i) {
      const stone = S.skillStones.find(x => x.id === st.stone_id);
      skillsHtml += `<div class="skill-row"><div class="slot-tag">${i + 1}</div>
        <div class="stone-slot"><span>技能石：${esc((stone && stone.name) || '技能石')}${stone ? ' · ' + stone.power + '威' : ''}</span>
        <button class="btn btn-sm" onclick="UI.clearStone()">移除</button></div></div>`;
    } else if (i === 4 && !fifthList.length) {
      skillsHtml += `<div class="skill-row"><div class="slot-tag fifth">第五</div>
        <select disabled><option>该精灵没有第五技能</option></select></div>`;
    } else {
      skillsHtml += `<div class="skill-row"><div class="slot-tag ${i === 4 ? 'fifth' : ''}">${i === 4 ? '第五' : i + 1}</div>
        <select onchange="UI.draftSkill(${i}, this.value)"><option value="0">${i === 4 ? '— 必须选择第五技能 —' : '— 选择技能 —'}</option>${moveOptions(skillPool(i), cur)}</select></div>`;
    }
  }
  const evNames = ['攻击', '特攻', '防御', '特防', '速度', '体力'];
  const evs = evNames.map((n, i) => `<label class="field">${n}<input type="number" min="0" max="255" value="${(d.ev || [])[i] || 0}" oninput="UI.draftEv(${i}, this.value)"></label>`).join('');
  const dmg0 = (((d.resist || {}).damage) || [0, 0, 0]);
  const R = resistRulesCfg();
  let ctrl = '', unctrl = '';
  for (const kind of ['control', 'uncontrol']) {
    const pairs = resistPairs(kind);
    let html = '';
    for (let i = 0; i < 3; i++) {
      const [sid, val] = pairs[i];
      html += `<div class="resist-pair">
        <select onchange="UI.draftResistStatus('${kind}', ${i}, this.value)">${resistOptions(kind, i, sid)}</select>
        <input type="number" min="${R.base || 5}" max="${R.panelMax || 55}" step="1" value="${val}" oninput="UI.draftResistValue('${kind}', ${i}, this.value)">
      </div>`;
    }
    if (kind === 'control') ctrl = html; else unctrl = html;
  }
  const insOpts = (cur) => `<option value="0">— 空刻印 —</option>` + (o.inscriptions || []).map(x => `<option value="${x.id}" ${x.id === cur ? 'selected' : ''}>${esc(x.name)}</option>`).join('');
  let gemHtml = '';
  for (let i = 0; i < 3; i++) {
    const ins = (d.inscriptions || [])[i] || 0;
    const g = (d.gems || [])[i];
    const gsel = (g && (g.type_id || g.id)) || 'none';
    const gens = S.gems.map(x => `<option value="${x.id}" ${x.id === gsel ? 'selected' : ''}>${esc(x.name)}</option>`).join('');
    const ginfo = S.gems.find(x => x.id === gsel);
    const lv = g ? (g.level || 1) : 1;
    const lvOpts = (ginfo && ginfo.levels && ginfo.levels.length ? ginfo.levels : [1]).map(l => `<option value="${l}" ${l === lv ? 'selected' : ''}>Lv${l}</option>`).join('');
    gemHtml += `<div class="gem-row"><div class="g-idx">刻印${i + 1}</div>
      <select onchange="UI.draftIns(${i}, this.value)">${insOpts(ins)}</select>
      <select onchange="UI.draftGemType(${i}, this.value)" ${ins ? '' : 'disabled'}>${ins ? gens : `<option>先装刻印</option>`}</select>
      <select onchange="UI.draftGemLevel(${i}, this.value)" ${ins && g ? '' : 'disabled'}>${lvOpts}</select></div>`;
  }
  body.innerHTML = `
  <div class="editor-scroll">
    <div class="ed-head">
      <img src="${portrait(d.pet_id)}" alt="">
      <div><h3>${esc(d.name || petName(d.pet_id))}</h3>
        <div class="muted" style="margin-top:4px">#${d.pet_id} · ${esc((o.pet.typeNames || []).join('/'))} · ${esc(o.pet.role || '')}</div></div>
      <div style="margin-left:auto;display:flex;gap:6px">
        <button class="btn btn-sm" onclick="UI.applyRecommend()">套用默认</button>
        <button class="btn btn-sm btn-cyan" onclick="UI.saveCustomPet()">保存客制配置</button>
      </div>
    </div>
    <div class="ed-section"><h4>基础信息 <small>性格/特性随种族值默认：物攻→固执+强袭，特攻→保守+精神</small></h4>
      <div class="form-grid c3">
        <label class="field">天赋（0-31）<input type="number" min="0" max="31" value="${d.iv ?? 31}" oninput="UI.draftField('iv', +this.value)"></label>
        <label class="field">性格<select onchange="UI.draftField('nature_id', +this.value)">${natures}</select></label>
        <label class="field">通用特性<select onchange="UI.draftField('trait_id', +this.value)">${traits}</select></label>
      </div>
    </div>
    <div class="ed-section"><h4>技能配置 <small>${(d.moves || []).some(m => (m.sources || []).includes('oracle')) || d.oracle_on ? '<span class="badge cyan">神谕已开启</span>' : ''}</small></h4>
      <div class="stone-row">
        <label class="field">技能石（可选，最多 1 个）<select onchange="UI.draftStone(this.value)">${stoneOpts}</select></label>
        <label class="field">占用槽位<select onchange="UI.draftStoneSlot(this.value)" ${st ? '' : 'disabled'}>${stoneSlotOpts}</select></label>
      </div>
      ${st ? `<div class="stone-note">技能石将替换第 ${st.replace_slot + 1} 槽的常规技能并在战斗中按石之力结算（第 5 槽不可替换，最多携带 1 个技能石）。</div>` : ''}
      ${skillsHtml}
    </div>
    <div class="ed-section"><h4>学习力与抗性 <small class="ev-total" id="ev-total">总和 ${(d.ev || []).reduce((a, b) => a + (+b || 0), 0)} / 510</small></h4>
      <div class="form-grid c6" style="margin-bottom:10px">${evs}</div>
      <div class="form-grid c3" style="margin-bottom:8px">
        <label class="field">暴击抗性<small>0-35</small><input type="number" min="0" max="35" value="${dmg0[0] || 0}" oninput="UI.draftResistDamage(0,this.value)"></label>
        <label class="field">固定伤害抗性<small>0-35</small><input type="number" min="0" max="35" value="${dmg0[1] || 0}" oninput="UI.draftResistDamage(1,this.value)"></label>
        <label class="field">百分比伤害抗性<small>0-35</small><input type="number" min="0" max="35" value="${dmg0[2] || 0}" oninput="UI.draftResistDamage(2,this.value)"></label>
      </div>
      <div class="form-grid" style="margin-top:9px">
        <div><div class="muted" style="font-size:11px;margin-bottom:4px">控制类异常抗性</div>${ctrl}</div>
        <div><div class="muted" style="font-size:11px;margin-bottom:4px">非控制类异常抗性</div>${unctrl}</div>
      </div>
    </div>
    <div class="ed-section"><h4>刻印与宝石 <small>每枚刻印最多 1 颗 · 一/二代互斥</small></h4>
      ${gemHtml}
    </div>
  </div>
  <div class="ed-actions">
    <span class="hint" id="draft-status">修改后请点击“校验并应用”</span>
    <button class="btn btn-sm" onclick="UI.resetDraft()">还原</button>
    <button class="btn btn-primary btn-sm" onclick="UI.applyDraft()">校验并应用</button>
  </div>`;
}
function updateEvTotal() {
  const t = (S.draft.ev || []).reduce((a, b) => a + (+b || 0), 0);
  const el = $('#ev-total'); if (!el) return;
  el.textContent = `总和 ${t} / 510`; el.classList.toggle('over', t > 510);
}
function applyDraftToTeam() {
  S.teams[S.activeTeam][S.selSlot] = clone(S.draft);
}

/* ================= battle room ================= */
function renderBattle() {
  const root = $('#battle-root');
  if (S.live) { renderLive(root); return; }
  if (S.bp) { renderBp(root); return; }
  renderSetup(root);
}
function teamSummary(teamKey) {
  const team = S.teams[teamKey] || [];
  const ts = S.teamSettings[teamKey] || {};
  const title = (S.titles.find(t => t.id === ts.title_id) || {}).name || '—';
  const suit = (S.suits.find(t => t.id === ts.suit_id) || {}).name || '—';
  const head = `<div class="opt-hint" style="flex-basis:100%;margin-bottom:2px">称号：${esc(title)} · 套装：${esc(suit)}${team.length !== (S.limits.bp ? S.limits.bp.teamSize : 12) ? ` · 当前 ${team.length} 只（BP 要求携带 ${(S.limits.bp ? S.limits.bp.teamSize : 12)} 只）` : ''}</div>`;
  if (!team.length) return `<div class="opt-hint">阵容 ${teamKey} 为空，请先到配置室添加精灵。</div>`;
  return head + team.map(c => `<div class="setup-pet"><img src="${portrait(c.pet_id)}" alt="">
    <div><div class="sp-name">${esc(c.name || petName(c.pet_id))}</div>
    <div class="sp-sub">天赋 ${c.iv} · ${(c.skills || []).filter(Boolean).length} 技能 · ${(c.gems || []).filter(Boolean).length} 宝石${c.skill_stone ? ' · 带技能石' : ''}</div></div></div>`).join('');
}
function renderSetup(root) {
  const st = S.setup;
  const teamOpts = (cur) => ['A', 'B'].map(k => `<option value="${k}" ${k === cur ? 'selected' : ''}>阵容 ${k}（${(S.teams[k] || []).length} 只）</option>`).join('');
  const stratOpts = (cur) => [['easy', '入门 · 启发式'], ['normal', '均衡 · 伊优权重'], ['hard', '高手 · 巴鲁斯权重']]
    .map(([v, n]) => `<option value="${v}" ${v === cur ? 'selected' : ''}>${n}</option>`).join('');
  const isAI = st.mode === 'ai';
  root.innerHTML = `<div class="setup-wrap">
    <div class="row" style="gap:12px;flex-wrap:wrap">
      <div class="seg">
        <button class="${st.mode === 'human' ? 'active' : ''}" onclick="UI.setSetup('mode','human')">人机对战</button>
        <button class="${st.mode === 'ai' ? 'active' : ''}" onclick="UI.setSetup('mode','ai')">AI 对弈</button>
      </div>
      ${isAI ? `<div class="seg cyan">
        <button class="${st.sub === 'auto' ? 'active' : ''}" onclick="UI.setSetup('sub','auto')">自动对战</button>
        <button class="${st.sub === 'sandbox' ? 'active' : ''}" onclick="UI.setSetup('sub','sandbox')">手动沙盘</button>
      </div>` : ''}
      <div class="opt-hint" style="margin-left:auto">${isAI && st.sub === 'sandbox' ? '双方行动均可由你逐步指定，也可随时让本侧 AI 代打当前一步。' : isAI ? '双方 AI 自动打完整局，可直接观看逐帧回放。' : '你手动指挥蓝方，红方由所选 AI 模型自动决策。'}</div>
    </div>
    <div class="setup-cards">
      <div class="panel setup-card blue">
        <h3>蓝方 · ${isAI ? 'AI 1' : '你（手动）'} <span class="badge cyan">Side 1</span></h3>
        <label class="field">出战阵容<select onchange="UI.setSetup('side1Team',this.value)">${teamOpts(st.side1Team)}</select></label>
        <div class="setup-pets">${teamSummary(st.side1Team)}</div>
        ${isAI ? `<label class="field">AI 模型 / 难度<select onchange="UI.setSetup('strat1',this.value)">${stratOpts(st.strat1)}</select></label>` : `<div class="opt-hint">规则结算由本地 C++ 引擎完成；你每回合选择技能、换宠或待机。</div>`}
      </div>
      <div class="vs-badge">VS</div>
      <div class="panel setup-card red">
        <h3><span class="badge red">Side 2</span> 红方 · AI <span id=""></span></h3>
        <label class="field">出战阵容<select onchange="UI.setSetup('side2Team',this.value)">${teamOpts(st.side2Team)}</select></label>
        <div class="setup-pets">${teamSummary(st.side2Team)}</div>
        <label class="field">AI 模型 / 难度<select onchange="UI.setSetup('strat2',this.value)">${stratOpts(st.strat2)}</select></label>
      </div>
    </div>
    <div class="setup-foot">
      <div class="hint">规则说明：双方各携带 12 只，BP 阶段先禁用对方 3 只，再从剩余 9 只中选择 6 只出战。技能 / 魂印 / 刻印 / 宝石 / 套装 / 称号 / 抗性 / 技能石均经过逐只合法性校验，任一精灵不合法则禁止开战。</div>
      <button class="btn btn-primary" onclick="UI.startBattle()" id="start-battle-btn">开始对战（进入 BP）</button>
    </div>
    ${renderValidationPanel()}
  </div>`;
}
function renderValidationPanel() {
  const data = S.validation;
  if (!data || data.ok) return '';
  const sides = data.sides || {};
  let rows = '';
  ['side1', 'side2'].forEach(key => {
    const s = sides[key] || {};
    const errs = s.team_errors || [];
    const bad = s.invalid_pets || [];
    if (!errs.length && !bad.length) return;
    rows += `<div class="val-side"><div class="val-side-head ${key === 'side1' ? 'blue' : 'red'}">${esc(s.label || (key === 'side1' ? '蓝方' : '红方'))}</div>`;
    errs.forEach(e => { rows += `<div class="val-team-err">阵容问题：${esc(e)}</div>`; });
    bad.forEach(p => {
      rows += `<div class="val-pet"><div class="val-pet-head">第 ${p.slot} 槽 · ${esc(p.name || ('#' + p.pet_id))} <span class="muted">#${p.pet_id}</span></div>
        <ul>${(p.errors || []).map(x => `<li>${esc(x)}</li>`).join('')}</ul></div>`;
    });
    rows += `</div>`;
  });
  return `<div class="panel validation-panel">
    <div class="panel-head">对战前合法性校验未通过 <span class="sub">只有全部精灵合法才允许进入 BP 与开战</span></div>
    <div class="val-body">${rows || '<div class="val-team-err">阵容校验失败</div>'}</div>
  </div>`;
}
function renderBp(root) {
  const bp = S.bp;
  if (!bp) { renderSetup(root); return; }
  const turn = bp.turn;
  const done = bp.phase === 'done';
  const editing = done && !!S.bpEdit;
  const edit = editing ? (S.bpEditTarget || { side: 0, action: 'pick' }) : { side: 0, action: 'pick' };
  const countsOk = done && bp.sides.every(s => (s.picks || []).length === 6 && (s.bans || []).length === 3);
  let status, targetSide = -1, act = '';
  if (done) {
    status = editing
      ? `手动调整中：当前编辑「${edit.side === 0 ? '蓝方' : '红方'}${edit.action === 'ban' ? '禁用' : '出战'}」，点击卡片增删；完成调整后确认开战。`
      : 'BP 已完成：可点击「手动调整 BP」修改 AI 的禁用与出战选择。';
  } else if (turn) {
    targetSide = turn.action === 'ban' ? 1 - turn.side : turn.side;
    act = turn.action;
    status = `${turn.label}${turn.action === 'ban' ? `禁用${turn.label === '蓝方' ? '红方' : '蓝方'}` : '选择己方出战'}：还需 ${turn.remaining} 只（${turn.done}/${turn.need}）`;
  } else {
    status = '正在等待 BP 状态…';
  }
  const sideHtml = (s, idx) => {
    let isEditTarget = false;
    let editAct = '';
    if (editing) {
      if (edit.action === 'pick') { isEditTarget = idx === edit.side; editAct = 'pick'; }
      else { isEditTarget = idx === 1 - edit.side; editAct = 'ban'; }
    }
    const isTarget = (!done && idx === targetSide) || isEditTarget;
    const cards = (s.cards || []).map(c => {
      let tag = '';
      let clickable = false;
      let onclick = '';
      if (c.picked) tag = '<span class="bp-tag picked">已选</span>';
      if (c.removed) tag = '<span class="bp-tag banned">已禁用</span>';
      if (!done) {
        if (idx === targetSide && act === 'ban' && !c.removed) { clickable = true; onclick = `UI.bpBan(${c.slot})`; }
        if (idx === targetSide && act === 'pick' && !c.removed && !c.picked) { clickable = true; onclick = `UI.bpPick(${c.slot})`; }
      } else if (isEditTarget) {
        if (editAct === 'pick') {
          const canRemove = c.picked;
          const canAdd = !c.removed && !c.picked && (s.picks || []).length < 6;
          if (canRemove || canAdd) { clickable = true; onclick = `UI.bpAdjust(${edit.side},'pick',${c.slot})`; }
        } else {
          const editorBans = (bp.sides[edit.side].bans || []).length;
          const canRemove = c.removed;
          const canAdd = !c.removed && !c.picked && editorBans < 3;
          if (canRemove || canAdd) { clickable = true; onclick = `UI.bpAdjust(${edit.side},'ban',${c.slot})`; }
        }
      }
      return `<div class="bp-card ${c.removed ? 'removed' : ''} ${c.picked ? 'picked' : ''} ${clickable ? 'clickable' : ''}" ${clickable ? `onclick="${onclick}"` : ''}>
        <img src="${portrait(c.pet_id)}" alt="">
        <div class="bp-card-name">${esc(c.name)}</div>
        <div class="bp-card-sub">#${c.pet_id} · 评分 ${c.score}</div>${tag}</div>`;
    }).join('');
    const ctrl = s.controller === 'human' ? '你（手动）' : (s.controller === 'ai' ? 'AI' : '手动/可代决策');
    return `<div class="panel bp-side ${idx === 0 ? 'blue' : 'red'} ${isTarget ? 'target' : ''}">
      <h3>${s.label} · ${ctrl} <span class="badge ${idx === 0 ? 'cyan' : 'red'}">${s.key}</span></h3>
      <div class="opt-hint">已选 ${s.picks.length}/6 · 已禁用对方 ${(s.bans || []).length}/3 · 已被对方禁用 ${s.banned_out.length} 只</div>
      <div class="bp-grid">${cards}</div>
    </div>`;
  };
  const log = (bp.log || []).slice(-8).reverse().map(x => `<div class="bp-log-line">${esc(x)}</div>`).join('');
  let footer = '';
  if (done) {
    const p1 = (bp.sides[0].picks || []).map(i => bp.sides[0].cards[i].name).join(' / ');
    const p2 = (bp.sides[1].picks || []).map(i => bp.sides[1].cards[i].name).join(' / ');
    const targetBtn = (side, action, text) => {
      const active = edit.side === side && edit.action === action;
      return `<button class="btn btn-sm ${active ? 'btn-primary' : ''}" onclick="UI.bpSetEditTarget(${side},'${action}')">${text}</button>`;
    };
    footer = `<div class="bp-done"><div><b class="blue">蓝方出战：</b>${esc(p1)}</div><div><b class="red">红方出战：</b>${esc(p2)}</div></div>`;
    if (editing) {
      footer += `<div class="controls-row bp-edit-bar">
        <span class="opt-hint">手动调整对象：</span>
        ${targetBtn(0, 'pick', '蓝方出战')}${targetBtn(1, 'pick', '红方出战')}
        ${targetBtn(0, 'ban', '蓝方禁用')}${targetBtn(1, 'ban', '红方禁用')}
        <span class="opt-hint">蓝方 选 ${(bp.sides[0].picks || []).length}/6 · 禁 ${(bp.sides[0].bans || []).length}/3 ｜ 红方 选 ${(bp.sides[1].picks || []).length}/6 · 禁 ${(bp.sides[1].bans || []).length}/3</span>
      </div>
      <div class="controls-row">
        <button class="btn btn-primary" onclick="UI.bpFight()" ${countsOk ? '' : 'disabled'}>确认并开战</button>
        <button class="btn btn-sm" onclick="UI.bpEditStop()">退出调整</button>
        <button class="btn btn-sm" onclick="UI.bpReset()">返回对战设置</button>
      </div>`;
    } else {
      footer += `<div class="controls-row">
        <button class="btn btn-primary" onclick="UI.bpFight()" ${countsOk ? '' : 'disabled'}>确认并开战</button>
        <button class="btn btn-sm btn-cyan" onclick="UI.bpEditStart()">手动调整 BP</button>
        <button class="btn btn-sm" onclick="UI.bpReset()">返回对战设置</button>
      </div>`;
    }
  } else {
    footer = `<div class="controls-row">
      <button class="btn btn-primary" onclick="UI.bpAutoStep()">AI 代决策当前步</button>
      <button class="btn btn-sm" onclick="UI.bpReset()">返回对战设置</button>
      <span class="opt-hint">点击${act === 'ban' ? '对方' : '己方'}高亮卡片完成${act === 'ban' ? '禁用' : '选择'}；禁用 3 只后从剩余 9 只中选 6 只。</span></div>`;
  }
  root.innerHTML = `<div class="bp-wrap">
    <div class="panel bp-status"><div class="bp-status-title">BP 环节 · 12 携带 → 禁用 3 只 → 剩余 9 选 6</div>
      <div class="bp-status-text">${esc(status)}</div></div>
    <div class="bp-cards">${sideHtml(bp.sides[0], 0)}${sideHtml(bp.sides[1], 1)}</div>
    ${footer}
    <div class="panel bp-log"><div class="panel-head">BP 记录 <span class="sub">${(bp.log || []).length} 条</span></div><div class="bp-log-body">${log || '<div class="hint muted">尚无决策</div>'}</div></div>
  </div>`;
}
function finishFrameFromSample(sm) {
  return {
    round: sm.round || 0, stateName: sm.stateName || '',
    hp: sm.hp || [0, 0], maxHp: sm.maxHp || [1, 1],
    names: sm.petNames || ['—', '—'], ids: sm.petIds || [0, 0],
    levels: sm.levels || [[0, 0, 0, 0, 0, 0], [0, 0, 0, 0, 0, 0]],
    petSlots: sm.petSlots || [0, 0], events: sm.events || [],
  };
}
function frameFromSnapshot(snap) {
  if (!snap) return null;
  const p0 = snap.player0 || {}, p1 = snap.player1 || {};
  const pet0 = p0.pet || {}, pet1 = p1.pet || {};
  return {
    round: snap.round || 0, stateName: snap.stateName || '',
    hp: [pet0.hp || 0, pet1.hp || 0], maxHp: [pet0.maxHp || 1, pet1.maxHp || 1],
    names: [pet0.name || '—', pet1.name || '—'], ids: [pet0.id || 0, pet1.id || 0],
    levels: [pet0.levels || [0, 0, 0, 0, 0, 0], pet1.levels || [0, 0, 0, 0, 0, 0]],
    petSlots: [p0.onStage || 0, p1.onStage || 0], events: [],
  };
}
function abnormalsFromSnap(snap) {
  const out = [[], []];
  if (!snap) return out;
  [0, 1].forEach(side => {
    const arr = (snap['player' + side] && snap['player' + side].abnormalStates) || [];
    out[side] = arr.map(a => ({
      id: a.id,
      name: a.name || statusLabel(a.id),
      remaining: a.remaining,
    }));
  });
  return out;
}
function renderStage(frame, extra) {
  extra = extra || {};
  if (!frame) frame = { round: 0, stateName: '', hp: [0, 0], maxHp: [1, 1], names: ['—', '—'], ids: [0, 0], levels: [[0, 0, 0, 0, 0, 0], [0, 0, 0, 0, 0, 0]], petSlots: [0, 0], events: [] };
  const abnormals = extra.abnormals || [[], []];
  function fighter(side) {
    const hp = Math.max(0, frame.hp[side] || 0), mx = Math.max(1, frame.maxHp[side] || 1);
    const pct = Math.min(100, Math.max(0, hp * 100 / mx));
    const cls = pct <= 25 ? 'low' : pct <= 55 ? 'mid' : '';
    const dead = hp <= 0 ? 'dead' : '';
    const lv = frame.levels[side] || [];
    const lvHtml = lv.map((v, i) => v ? `<span>${statName(i)} <b>${v > 0 ? '+' : ''}${v}</b></span>` : '').join('');
    const ab = abnormals[side] || [];
    const abHtml = ab.length
      ? ab.map(a => `<span class="status-pill ${isControlStatus(a.id) ? 'ctrl' : ''}">${esc(a.name)}${a.remaining != null ? ` ${a.remaining}回合` : ''}</span>`).join('')
      : '<span class="status-none">无异常</span>';
    const id = frame.ids[side] || 0;
    const nm = frame.names[side] || (id ? petName(id) : '—');
    const sub = id ? `#${id}` : '';
    return `<div class="fighter ${side === 0 ? 'left' : 'right'} ${dead}">
      ${id ? `<img src="${portrait(id)}" alt="${esc(nm)}">` : `<div style="width:176px;height:176px;display:grid;place-items:center;color:var(--dim);font-size:30px">?</div>`}
      <div class="fighter-info">
        <div class="fighter-name">${esc(nm)} <span class="muted" style="font-size:11px;font-weight:400">${sub}</span></div>
        <div class="fighter-tags">${lvHtml}</div>
        <div class="fighter-status"><span class="fs-label">异常</span>${abHtml}</div>
        <div class="hpbar ${cls}"><i style="width:${pct}%"></i></div>
        <div class="hp-num">${hp} <span class="muted" style="font-weight:400">/ ${mx}</span></div>
      </div></div>`;
  }
  return `<div class="arena">
    <div class="arena-top"><div class="round-pill">回合 ${frame.round || 0}</div>
      <div class="state-pill">${esc(extra.stateName != null ? extra.stateName : (frame.stateName || ''))}</div></div>
    <div class="center-orbs"></div>
    ${fighter(0)}${fighter(1)}
  </div>`;
}
const NOISE_EVENTS = new Set(['EVENT_HIT', 'EVENT_PP_REDUCED', 'EVENT_ATTACK_RESOLVED', 'EVENT_BEFORE_SKILL_HIT',
  'EVENT_SKILL_ARMOR_RESOLVED', 'EVENT_HP_EXHAUSTED', 'EVENT_HP_TO_ZERO', 'EVENT_HEAL_AT_FULL', 'EVENT_ENTER_STAGE',
  'EVENT_OPPONENT_DEFEATED', 'EVENT_STAT_BOOSTS_LOST', 'EVENT_UNKNOWN']);
function isDeathEvent(t) {
  t = String(t || '');
  return t === 'EVENT_DEATH' || t === 'EVENT_OPPONENT_DEFEATED' || /(^|_)KILL(S|ED)?($|_)/.test(t);
}
function eventEntry(ev, idx, sm) {
  const t = String(ev.type || 'EVENT');
  if (NOISE_EVENTS.has(t)) return null;
  const actor = ev.actor, target = ev.target, amount = ev.amount || ev.value || 0;
  const whoName = (side) => {
    const nm = sm && sm.petNames && (side === 0 || side === 1) ? sm.petNames[side] : '';
    return nm ? `${sideName(side)} ${nm}` : sideName(side);
  };
  let kind = 'other', text = '';
  if (t === 'EVENT_ATTACK_BLOCKED') {
    kind = 'status';
    const who = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(who)} 的攻击被抵挡`;
  } else if (t === 'EVENT_SHIELD_BROKEN' || t === 'EVENT_BREAK') {
    kind = 'dmg';
    const who = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(who)} 的护盾被击破`;
  } else if (t === 'EVENT_SKILL_INVALID') {
    kind = 'status';
    text = `${whoName(actor)} 的技能未能生效`;
  } else if (t === 'EVENT_STAT_REMOVED') {
    kind = 'status';
    const who = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(who)} 的强化被消除`;
  } else if (t === 'EVENT_VANISH') {
    kind = 'status';
    const who = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(who)} 进入隐匿`;
  } else if (isDeathEvent(t)) {
    kind = 'death';
    const victim = (target === 0 || target === 1) ? target : null;
    text = victim != null ? `${whoName(victim)} 被击倒！` : `精灵被击倒！`;
  } else if (/TAKE_DAMAGE|DAMAGE/.test(t)) {
    kind = 'dmg';
    const victim = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(victim)} 受到 ${amount} 点伤害`;
  } else if (/SKILL_USED|SKILL/.test(t)) {
    kind = 'skill';
    text = `${whoName(actor)} 使用技能${ev.skillName ? '「' + ev.skillName + '」' : (amount ? ' · ' + amount : '')}`;
  } else if (/SWITCH/.test(t)) {
    kind = 'switch';
    text = `${whoName(actor)} 切换精灵`;
  } else if (t === 'EVENT_ANOMALY_APPLIED') {
    kind = 'status';
    const victim = (target === 0 || target === 1) ? target : actor;
    const nm = statusLabel(amount);
    text = isControlStatus(amount)
      ? `${whoName(victim)} 陷入控制效果「${nm}」`
      : `${whoName(victim)} 受到异常「${nm}」`;
  } else if (t === 'EVENT_CONTROLLED') {
    kind = 'status';
    const victim = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(victim)} 被控制`;
  } else if (t === 'EVENT_ANOMALY_RESISTED') {
    kind = 'status';
    const victim = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(victim)} 抵抗了异常「${statusLabel(amount)}」`;
  } else if (t === 'EVENT_ANOMALY_IMMUNED' || t === 'EVENT_ANOMALY_ATTACH_LOW_CHANCE') {
    kind = 'status';
    const victim = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(victim)} 免疫了异常「${statusLabel(amount)}」`;
  } else if (t === 'EVENT_ANOMALY_EXPIRED') {
    kind = 'status';
    const victim = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(victim)} 的异常「${statusLabel(amount)}」结束`;
  } else if (t === 'EVENT_RESISTANCE_TRIGGERED') {
    kind = 'status';
    const victim = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(victim)} 触发异常抗性${amount ? '（' + amount + '%）' : ''}`;
  } else if (t === 'EVENT_STAT_CHANGED') {
    kind = 'status';
    const who = (target === 0 || target === 1) ? target : actor;
    const d = ev.levelDelta || 0;
    text = `${whoName(who)} ${statName(ev.statIndex)} ${d > 0 ? '+' : ''}${d}${ev.levelAfter != null ? '（当前 ' + ev.levelAfter + '）' : ''}`;
  } else if (t === 'EVENT_HEAL_RESTORED') {
    kind = 'other';
    const who = (target === 0 || target === 1) ? target : actor;
    text = `${whoName(who)} 恢复 ${amount} 点体力`;
  } else if (/ANOMALY|STATUS|STAT/.test(t)) {
    kind = 'status';
    text = `${whoName(target != null ? target : actor)} ${t.replace('EVENT_', '')}${amount ? ' · ' + amount : ''}`;
  } else {
    text = `${t.replace('EVENT_', '')}${amount ? ' · ' + amount : ''}`;
  }
  return { idx, round: sm.round || 0, kind, text, raw: t };
}
function buildLog(tape, actions, upto, filter) {
  const entries = [];
  let lastRound = null;
  const actionByRound = {};
  (actions || []).forEach(a => { (actionByRound[a.round] = actionByRound[a.round] || []).push(a); });
  const seenActionRounds = {};
  for (let i = 0; i <= upto && i < tape.length; i++) {
    const sm = tape[i];
    const r = sm.round || 0;
    if (r !== lastRound) {
      entries.push({ idx: i, round: r, kind: 'round', text: `—— 第 ${r} 回合 ——` });
      lastRound = r;
      if (!seenActionRounds[r] && actionByRound[r]) {
        seenActionRounds[r] = true;
        actionByRound[r].forEach(a => entries.push({ idx: i, round: r, kind: (a.type === ACT_MED ? 'med' : 'skill'), text: a.label || '行动' }));
      }
    }
    (sm.events || []).forEach(ev => { const en = eventEntry(ev, i, sm); if (en) entries.push(en); });
  }
  if (filter && filter !== 'all') return entries.filter(e => e.kind === filter || e.kind === 'round');
  return entries;
}
function timelineRounds(tape) {
  const rounds = [];
  tape.forEach((sm, i) => {
    const r = sm.round || 0;
    let cur = rounds.length ? rounds[rounds.length - 1] : null;
    if (!cur || cur.round !== r) {
      cur = { round: r, idx: i, endIdx: i, death: false };
      rounds.push(cur);
    } else {
      cur.endIdx = i;
    }
    if ((sm.events || []).some(e => isDeathEvent(e.type))) cur.death = true;
  });
  return rounds;
}
function roundState(tape, curIdx) {
  const rounds = timelineRounds(tape || []);
  if (!rounds.length) return { rounds: [], pos: 0, total: 0, current: null, lastRound: 0 };
  let pos = 0;
  for (let i = 0; i < rounds.length; i++) {
    if ((rounds[i].idx || 0) <= curIdx) pos = i;
  }
  return { rounds, pos, total: rounds.length, current: rounds[pos], lastRound: rounds[rounds.length - 1].round || 0 };
}
function roundTargetIndex(tape, curIdx, delta) {
  const rs = roundState(tape, curIdx);
  if (!rs.rounds.length) return curIdx;
  const p = Math.max(0, Math.min(rs.rounds.length - 1, rs.pos + delta));
  return rs.rounds[p].endIdx;
}
function partySnapshotForFrame(snapshots, finalSnap, idx, frame, tape) {
  if (tape && idx >= tape.length - 1 && finalSnap) return finalSnap;
  if (!snapshots || !snapshots.length) return finalSnap || null;
  const r = frame && frame.round != null ? frame.round : 0;
  for (const s of snapshots) {
    if ((s.round || 0) > r) return s;
  }
  return finalSnap || snapshots[snapshots.length - 1];
}
function rosterStripHtml(snap, frame) {
  const side = (si) => {
    const p = (snap && snap['player' + si]) || {};
    const party = Array.isArray(p.party) ? p.party : [];
    const label = si === 0 ? '蓝方' : '红方';
    if (!party.length) return `<div class="rs-side ${si === 0 ? 'blue' : 'red'}"><div class="rs-label">${label}<br>—</div><div class="rs-empty">暂无队伍快照</div></div>`;
    let alive = 0;
    const cells = party.map((pet, idx) => {
      const hp = Math.max(0, +pet.hp || 0);
      const mx = Math.max(1, +pet.maxHp || 1);
      const dead = pet.alive === false || hp <= 0;
      if (!dead) alive++;
      const pct = dead ? 0 : Math.min(100, Math.max(0, hp * 100 / mx));
      const cls = dead ? 'dead' : (pct <= 25 ? 'low' : (pct <= 55 ? 'mid' : ''));
      const active = !!pet.onStage || (frame && frame.petSlots && +frame.petSlots[si] === idx);
      const nm = pet.name || (pet.id ? petName(pet.id) : '—');
      return `<div class="rs-pet ${cls} ${active ? 'active' : ''}" title="${esc(nm)} · ${dead ? '已阵亡' : hp + '/' + mx}${active ? ' · 当前场上' : ''}">
        ${pet.id ? `<img src="${portrait(pet.id)}" alt="">` : `<div class="rs-noimg">?</div>`}
        <div class="rs-name">${esc(nm)}</div>
        <div class="rs-hp">${dead ? 'K.O.' : hp + '/' + mx}</div>
        <div class="rs-bar"><i style="width:${pct}%"></i></div>
      </div>`;
    }).join('');
    return `<div class="rs-side ${si === 0 ? 'blue' : 'red'}">
      <div class="rs-label">${label}<br><b>存活 ${alive}/${party.length}</b></div>
      <div class="rs-cells">${cells}</div>
    </div>`;
  };
  const alive = (si) => {
    const party = (snap && snap['player' + si] && snap['player' + si].party) || [];
    return party.filter(p => p.alive !== false && (+p.hp || 0) > 0).length;
  };
  return `<div class="panel roster-strip">${side(0)}<div class="rs-vs">${alive(0)} : ${alive(1)}</div>${side(1)}</div>`;
}
function logHtml(entries) {
  return entries.map(e => `<div class="log-line ${e.kind}"><span class="lr">R${e.round}</span><span>${esc(e.text)}</span></div>`).join('');
}
function updateLogScroll() {
  const el = $('.log-body'); if (el && S.logAutoScroll) el.scrollTop = el.scrollHeight;
}

/* -------- live battle (manual / auto playback) -------- */
function renderLive(root) {
  const lv = S.live;
  if (!lv) return;
  if (lv.kind === 'auto') { renderAutoLive(root); return; }
  // manual
  const snap = lv.snapshot || (lv.pendingInput && lv.pendingInput.snapshot);
  let frame = lv.tape.length ? finishFrameFromSample(lv.tape[lv.tape.length - 1]) : frameFromSnapshot(snap);
  if (!frame) { const t1 = S.teams[S.setup.side1Team], t2 = S.teams[S.setup.side2Team];
    frame = { round: 0, stateName: '准备开始', hp: [0, 0], maxHp: [1, 1],
      names: [t1[0] ? t1[0].name : '—', t2[0] ? t2[0].name : '—'], ids: [t1[0] ? t1[0].pet_id : 0, t2[0] ? t2[0].pet_id : 0],
      levels: [[0,0,0,0,0,0],[0,0,0,0,0,0]], petSlots: [0,0], events: [] }; }
  const entries = buildLog(lv.tape, lv.actions, lv.tape.length - 1, lv.filter || 'all');
  const rs = roundState(lv.tape, lv.tape.length - 1);
  const partySnap = (lv.done && lv.record && lv.record.final) ? lv.record.final : (lv.snapshot || snap);
  const inp = lv.pendingInput;
  const legal = (inp && inp.legal) || {};
  const pl = inp ? Number(inp.player || 0) : 0;
  let controls = '';
  if (lv.done && lv.record) {
    const m = lv.record.meta || {};
    const win = m.winner;
    controls += resultBanner(m);
  } else if (inp) {
    controls += `<div class="turn-banner">等待 <b class="${pl === 0 ? 'blue' : 'red'}">${sideName(pl)}</b> 行动 · 第 ${inp.round || 0} 回合 · ${esc(inp.stateName || inp.reason || '')}</div>`;
    controls += actionControls(inp, legal, pl);
    controls += `<div class="controls-row"><button class="btn btn-sm btn-cyan" onclick="UI.manualAiStep()">AI 代打此步</button>
      <button class="btn btn-sm btn-danger" onclick="UI.stopManual()">结束并返回设置</button>
      <span class="opt-hint">${lv.mode === 'sandbox' ? '手动沙盘：蓝方与红方的每一步都由你或 AI 代打指定。' : '人机对战：你操作蓝方，红方 AI 自动行动。'}</span></div>`;
  } else {
    controls += `<div class="turn-banner">正在等待引擎响应…</div>`;
  }
  root.innerHTML = `<div class="battle-layout">
    <div class="battle-main">
      <div class="panel" style="padding:0;overflow:hidden;border-radius:16px">${renderStage(frame, { abnormals: abnormalsFromSnap(partySnap) })}</div>
      <div class="panel battle-controls">${controls}</div>
      ${rosterStripHtml(partySnap, frame)}
    </div>
    <div class="panel log-panel">
      <div class="panel-head">战斗日志 <span class="sub">${rs.lastRound || 0} 回合</span></div>
      <div class="log-body">${logHtml(entries) || `<div class="hint muted" style="padding:14px">尚无事件</div>`}</div>
      <div class="timeline">${timelineHtml(lv.tape, lv.tape.length - 1)}</div>
    </div>
  </div>`;
  bindTimeline(lv.tape, 'live');
  updateLogScroll();
}
function resultBanner(meta) {
  const w = meta.winner;
  const cls = w === 0 ? 'win' : (w === 1 ? 'lose' : '');
  const txt = w === 0 ? '蓝方胜利' : (w === 1 ? '红方胜利' : (w === -1 ? '平局' : '对局结束'));
  return `<div class="result-banner ${cls}"><h3>${txt}</h3>
    <div class="grow">${esc(meta.created || '')} · 共 ${meta.round || 0} 回合 · ${esc(meta.mode === 'human' ? '人机对战' : (meta.submode === 'sandbox' ? 'AI 对弈 · 手动沙盘' : 'AI 对弈 · 自动对战'))}</div>
    <button class="btn btn-sm" onclick="UI.openLiveReplay()">查看复盘</button>
    <button class="btn btn-primary btn-sm" onclick="UI.backToSetup()">返回设置</button></div>`;
}
function actionControls(inp, legal, pl) {
  const mustPet = !!legal.mustChoosePet;
  const pets = (legal.pets || []).filter(p => p.usable && !p.onStage);
  const skills = (legal.skills || []).filter(s => s.usable);
  let html = '';
  if (mustPet) {
    html += `<div class="turn-banner">请选择下一只出战精灵</div><div class="switch-row">` + (legal.pets || []).filter(p => p.usable && !p.onStage).map(p => petBtn(p, true)).join('') + `</div>`;
    return html;
  }
  html += `<div class="action-grid">` + (legal.skills || []).slice(0, 5).map(sk => `
    <button class="action-btn" ${sk.usable ? '' : 'disabled'} onclick="UI.manualAct(${CMD_SKILL},${ACT_SKILL},${sk.index})">
      <span class="ab-name">${esc(sk.name)}</span>
      <span class="ab-meta">PP ${sk.pp}/${sk.maxPp}${sk.usable ? '' : ' · ' + esc(sk.reason || '不可用')}</span>
    </button>`).join('') + `</div>`;
  const meds = legal.medicines || [];
  if (meds.length) {
    html += `<div class="turn-banner" style="margin-top:2px">可使用药剂</div><div class="switch-row med-row">` +
      meds.map(m => `<button class="btn btn-sm med-btn" ${m.usable ? '' : 'disabled'} onclick="UI.manualAct(${CMD_MED},${ACT_MED},${m.index})" title="${esc(m.name)}${m.usable ? '' : ' · 当前不可用'}">${esc(m.name)} <span class="med-count">×${m.count}</span></button>`).join('') +
      `</div>`;
  }
  if (pets.length) {
    html += `<div class="turn-banner" style="margin-top:2px">可切换精灵</div><div class="switch-row">` + pets.map(p => petBtn(p, false)).join('') + `</div>`;
  }
  html += `<div class="switch-row">` + (legal.canSkip ? `<button class="btn btn-sm" onclick="UI.manualAct(${CMD_SKILL},${ACT_NONE},0)">本回合待机</button>` : '') + `</div>`;
  return html;
}
function petBtn(p, forced) {
  return `<button class="switch-btn" onclick="UI.manualAct(${CMD_PET},${ACT_PET},${p.slot})" title="${forced ? '选择出战' : '替换当前精灵'}">
    <img src="${portrait(p.id)}" alt=""><span><div class="sb-name">${esc(p.name)}</div><div class="sb-hp">${p.hp}/${p.maxHp}</div></span></button>`;
}
function timelineHtml(tape, curIdx) {
  const rounds = timelineRounds(tape);
  let curRound = 0;
  for (let i = 0; i <= curIdx && i < tape.length; i++) curRound = tape[i].round || 0;
  return rounds.map(r => `<button class="tl-pill ${r.round === curRound ? 'active' : ''}" data-idx="${r.endIdx}">${r.round}${r.death ? '<span class="tl-dot"></span>' : ''}</button>`).join('');
}
function bindTimeline(tape, which) {
  $$('.tl-pill').forEach(btn => btn.addEventListener('click', () => {
    const idx = Number(btn.dataset.idx);
    if (which === 'live' && S.live) { S.live.playIndex = idx; if (S.live.kind === 'manual') return; stopTimer(); S.live.playing = false; renderBattle(); }
    if (which === 'replay' && S.replay) { stopTimer(); S.replay.playIndex = idx; S.replay.playing = false; renderReplay(); }
  }));
}
function renderAutoLive(root) {
  const lv = S.live;
  const tape = lv.record.tape || [];
  if (!tape.length) { root.innerHTML = `<div class="replay-empty">对局没有事件帧</div>`; return; }
  const idx = Math.min(tape.length - 1, Math.max(0, lv.playIndex || 0));
  const frame = finishFrameFromSample(tape[idx]);
  const rs = roundState(tape, idx);
  const partySnap = partySnapshotForFrame(lv.record.snapshots, lv.record.final, idx, frame, tape);
  const entries = buildLog(tape, lv.record.actions, idx, lv.filter || 'all');
  const meta = lv.record.meta || {};
  const ended = idx >= tape.length - 1;
  root.innerHTML = `<div class="battle-layout">
    <div class="battle-main">
      <div class="panel" style="padding:0;overflow:hidden;border-radius:16px">${renderStage(frame, { abnormals: abnormalsFromSnap(partySnap) })}</div>
      <div class="panel battle-controls">
        ${ended ? resultBanner(meta) : ''}
        <div class="controls-row playback">
          <button class="btn btn-sm" onclick="UI.autoPrev()">◀ 上一回合</button>
          <button class="btn btn-primary btn-sm" onclick="UI.autoToggle()">${lv.playing ? '暂停' : '播放'}</button>
          <button class="btn btn-sm" onclick="UI.autoNext()">下一回合 ▶</button>
          <select onchange="UI.setSpeed(this.value)">
            ${[1, 2, 4, 8].map(s => `<option value="${s}" ${s === S.speed ? 'selected' : ''}>${s}× 速度</option>`).join('')}
          </select>
          <span class="round-read">回合 ${frame.round || 0} / ${rs.lastRound || 0}</span>
        </div>
        <div class="controls-row"><input type="range" min="0" max="${Math.max(0, rs.total - 1)}" value="${rs.pos}" oninput="UI.autoSeekRound(this.value)">
          <button class="btn btn-sm" onclick="UI.backToSetup()">返回设置</button>
          ${ended ? `<button class="btn btn-sm" onclick="UI.openLiveReplay()">打开复盘</button>` : ''}
        </div>
      </div>
      ${rosterStripHtml(partySnap, frame)}
      <div class="opt-hint">双 AI 对弈回放：蓝方策略「${esc(stratName(meta.strategies && meta.strategies.side1))}」 vs 红方策略「${esc(stratName(meta.strategies && meta.strategies.side2))}」</div>
    </div>
    <div class="panel log-panel">
      <div class="panel-head">战斗日志 <span class="sub">R${frame.round || 0} · ${esc(frame.stateName || '')}</span></div>
      <div class="log-body">${logHtml(entries) || `<div class="hint muted" style="padding:14px">尚无事件</div>`}</div>
      <div class="timeline">${timelineHtml(tape, idx)}</div>
    </div>
  </div>`;
  bindTimeline(tape, 'live');
  updateLogScroll();
}
function stratName(s) { return ({ easy: '入门', normal: '均衡', hard: '高手' })[s] || s || '—'; }

/* ================= replay room ================= */
async function refreshHistory() {
  const list = await call('list_battles');
  S.history = Array.isArray(list) ? list : [];
  $('#nav-replay-tag').textContent = S.history.length;
  renderHistory();
  if (S.replay) renderReplay();
}
function renderHistory() {
  const el = $('#history-list');
  $('#history-count').textContent = `${S.history.length} 场`;
  if (!S.history.length) {
    el.innerHTML = `<div class="replay-empty" style="padding:40px 12px">暂无对局记录</div>`; return;
  }
  el.innerHTML = S.history.map(h => {
    const t1 = (h.teams && h.teams.side1 || []).map(x => x.name).join(' / ') || '蓝方';
    const t2 = (h.teams && h.teams.side2 || []).map(x => x.name).join(' / ') || '红方';
    const win = h.winner === 0 ? '蓝方胜' : (h.winner === 1 ? '红方胜' : (h.winner === -1 ? '平局' : '—'));
    const mode = h.mode === 'human' ? '人机' : (h.submode === 'sandbox' ? 'AI·沙盘' : 'AI·自动');
    return `<div class="hist-item ${S.replay && S.replay.record.meta.id === h.id ? 'active' : ''}" onclick="UI.openReplay('${esc(h.id)}')">
      <div class="hi-top"><span class="badge ${h.winner === 0 ? 'cyan' : h.winner === 1 ? 'red' : ''}">${win}</span><span class="badge">${mode}</span><span class="hi-time">${esc((h.created || '').slice(5, 16))}</span>
        <button class="hist-del" title="删除这条对局记录" onclick="event.stopPropagation(); UI.deleteReplay('${esc(h.id)}')">删除</button></div>
      <div class="hi-teams">蓝：${esc(t1)}<br>红：${esc(t2)}</div>
      <div class="hi-foot">共 ${h.round || 0} 回合 · ${h.frames || 0} 帧</div>
    </div>`;
  }).join('');
}
async function openReplay(id) {
  loading(true, '读取对局记录…');
  const res = await call('get_battle', id);
  loading(false);
  if (res.error) { toast(res.error, 'err'); return; }
  stopTimer();
  S.replay = { record: res.record, playIndex: 0, playing: false, filter: 'all' };
  renderHistory(); renderReplay();
}
function renderReplay() {
  const root = $('#replay-main');
  if (!S.replay) {
    root.innerHTML = `<div class="replay-empty">还没有选择对局<br>完成一局对战后，会自动保存在这里</div>`;
    return;
  }
  const rec = S.replay.record, tape = rec.tape || [];
  if (!tape.length) { root.innerHTML = `<div class="replay-empty">这局记录没有事件带</div>`; return; }
  const idx = Math.min(tape.length - 1, Math.max(0, S.replay.playIndex || 0));
  const frame = finishFrameFromSample(tape[idx]);
  const rs = roundState(tape, idx);
  const partySnap = partySnapshotForFrame(rec.snapshots, rec.final, idx, frame, tape);
  const meta = rec.meta || {};
  const entries = buildLog(tape, rec.actions, idx, S.replay.filter);
  const ended = idx >= tape.length - 1;
  root.innerHTML = `
    <div class="replay-stage-wrap">
      <div class="panel" style="padding:0;overflow:hidden;border-radius:16px">${renderStage(frame, { abnormals: abnormalsFromSnap(partySnap) })}</div>
      <div style="margin-top:8px">${rosterStripHtml(partySnap, frame)}</div>
    </div>
    <div class="panel replay-log">
      <div class="panel-head">回合复盘 <span class="sub">${esc(meta.created || '')} · 共 ${meta.round || 0} 回合</span></div>
      <div class="controls-row playback" style="padding:9px 12px;border-bottom:1px solid var(--line)">
        <button class="btn btn-sm" onclick="UI.repPrev()">◀ 上一回合</button>
        <button class="btn btn-primary btn-sm" onclick="UI.repToggle()">${S.replay.playing ? '暂停' : '播放'}</button>
        <button class="btn btn-sm" onclick="UI.repNext()">下一回合 ▶</button>
        <select onchange="UI.setSpeed(this.value)">${[1, 2, 4, 8].map(s => `<option value="${s}" ${s === S.speed ? 'selected' : ''}>${s}×</option>`).join('')}</select>
        <input type="range" min="0" max="${Math.max(0, rs.total - 1)}" value="${rs.pos}" oninput="UI.repSeekRound(this.value)">
        <span class="round-read">回合 ${frame.round || 0} / ${rs.lastRound || 0}</span>
      </div>
      <div class="log-filters">
        ${[['all', '全部'], ['skill', '技能'], ['med', '药剂'], ['dmg', '伤害'], ['death', '击倒'], ['switch', '切换'], ['status', '状态']].map(([k, n]) => `<button class="${S.replay.filter === k ? 'active' : ''}" onclick="UI.setLogFilter('${k}')">${n}</button>`).join('')}
        <span class="opt-hint" style="margin-left:auto">${esc(meta.mode === 'human' ? '人机对战' : (meta.submode === 'sandbox' ? 'AI 对弈 · 手动沙盘' : 'AI 对弈 · 自动对战'))}</span>
      </div>
      <div class="log-body" id="replay-log-body">${logHtml(entries) || `<div class="hint muted" style="padding:14px">当前筛选无事件</div>`}</div>
      <div class="timeline">${timelineHtml(tape, idx)}</div>
    </div>`;
  bindTimeline(tape, 'replay');
  const lb = $('#replay-log-body'); if (lb && ended) lb.scrollTop = lb.scrollHeight;
}

/* ================= playback timer ================= */
function stopTimer() { if (S.timer) { clearInterval(S.timer); S.timer = null; } }
function startTimer(kind) {
  stopTimer();
  let acc = 0;
  const stepMs = 80;
  S.timer = setInterval(() => {
    if (kind === 'live' && S.live && S.live.kind === 'auto' && S.live.playing) {
      acc += stepMs * (S.speed || 1);
      if (acc < 700) return;
      acc = 0;
      const tape = S.live.record.tape || [];
      const max = tape.length - 1;
      if (S.live.playIndex >= max) { S.live.playing = false; stopTimer(); renderBattle(); return; }
      const next = roundTargetIndex(tape, S.live.playIndex, 1);
      S.live.playIndex = Math.min(max, next > S.live.playIndex ? next : max);
      if (S.live.playIndex >= max) S.live.playing = false;
      renderBattle();
    } else if (kind === 'replay' && S.replay && S.replay.playing) {
      acc += stepMs * (S.speed || 1);
      if (acc < 700) return;
      acc = 0;
      const tape = S.replay.record.tape || [];
      const max = tape.length - 1;
      if (S.replay.playIndex >= max) { S.replay.playing = false; stopTimer(); renderReplay(); return; }
      const next = roundTargetIndex(tape, S.replay.playIndex, 1);
      S.replay.playIndex = Math.min(max, next > S.replay.playIndex ? next : max);
      if (S.replay.playIndex >= max) S.replay.playing = false;
      renderReplay();
    } else { stopTimer(); }
  }, stepMs);
}

/* ================= UI actions ================= */
const UI = {
  // config
  selectSlot(i) { selectSlot(i); },
  async addPet(id) { await addPet(id); },
  removePet(i) { removePet(i); },
  draftField(k, v) { S.draft[k] = v; if (k === 'iv') S.draft.iv = Math.max(0, Math.min(31, v || 0)); },
  draftStone(v) {
    if (!v) { S.draft.skill_stone = null; renderEditorBody(); return; }
    const cur = S.draft.skill_stone || {};
    const slot = Number.isInteger(cur.replace_slot) ? cur.replace_slot : 0;
    S.draft.skill_stone = { stone_id: +v, replace_slot: slot };
    renderEditorBody();
  },
  draftStoneSlot(v) {
    if (!S.draft.skill_stone) return;
    S.draft.skill_stone.replace_slot = +v || 0;
    renderEditorBody();
  },
  clearStone() { S.draft.skill_stone = null; renderEditorBody(); },
  async saveCustomPet() {
    loading(true, '校验并保存客制配置…');
    const res = await call('save_custom_pet', clone(S.draft));
    loading(false);
    if (res.error) { toast('配置非法：' + res.error, 'err'); return; }
    S.customPets = res.custom_pets || S.customPets;
    S.draft = res.config;
    applyDraftToTeam(); persist(); renderConfig();
    toast(`已保存 ${S.draft.name || petName(S.draft.pet_id)} 的客制化配置（每只精灵保留 1 份）`, 'ok');
  },
  setTeamSetting(k, v) {
    S.teamSettings[S.activeTeam] = S.teamSettings[S.activeTeam] || {};
    S.teamSettings[S.activeTeam][k] = +v || 0;
    persist();
  },
  setPreset(id) { S.selPreset = id; },
  async saveTeamPreset() {
    const inp = $('#preset-name');
    const ts = S.teamSettings[S.activeTeam] || {};
    let name = ((inp && inp.value) || '').trim();
    if (!name) {
      const now = new Date();
      name = `阵容${S.activeTeam} ${String(now.getMonth() + 1).padStart(2, '0')}-${String(now.getDate()).padStart(2, '0')} ${String(now.getHours()).padStart(2, '0')}:${String(now.getMinutes()).padStart(2, '0')}`;
    }
    loading(true, '保存阵容预设…');
    const res = await call('save_team_preset', name, clone(S.teams[S.activeTeam] || []), ts.title_id, ts.suit_id);
    loading(false);
    if (res.error) { toast(res.error, 'err'); return; }
    S.savedTeams = res.saved_teams || [];
    const hit = S.savedTeams.find(x => x.name === name);
    S.selPreset = hit ? hit.id : (S.savedTeams.length ? S.savedTeams[S.savedTeams.length - 1].id : '');
    renderTeamPresets();
    toast(`已保存阵容「${name}」`, 'ok');
  },
  loadTeamPreset(id) {
    const p = S.savedTeams.find(x => x.id === id);
    if (!p) { toast('请选择要载入的阵容', 'err'); return; }
    S.teams[S.activeTeam] = clone(p.pets || []);
    S.teamSettings[S.activeTeam] = { title_id: p.title_id, suit_id: p.suit_id };
    S.selSlot = 0;
    persist(); renderConfig();
    toast(`已载入阵容「${p.name}」到阵容 ${S.activeTeam}`, 'ok');
  },
  async deleteTeamPreset(id) {
    if (!id) { toast('请选择要删除的阵容', 'err'); return; }
    const p = S.savedTeams.find(x => x.id === id);
    loading(true, '删除阵容预设…');
    const res = await call('delete_team_preset', id);
    loading(false);
    if (res.error) { toast(res.error, 'err'); return; }
    S.savedTeams = res.saved_teams || [];
    S.selPreset = S.savedTeams.length ? S.savedTeams[0].id : '';
    renderTeamPresets();
    toast(`已删除阵容「${(p && p.name) || ''}」`, 'ok');
  },
  draftOracle(v) { S.draft.oracle_on = !!v; renderEditorBody(); },
  draftSkill(i, v) { S.draft.skills = S.draft.skills || [0,0,0,0,0]; S.draft.skills[i] = +v || 0; },
  draftEv(i, v) { S.draft.ev = S.draft.ev || [0,0,0,0,0,0]; S.draft.ev[i] = Math.max(0, Math.min(255, +v || 0)); updateEvTotal(); },
  draftResistDamage(i, v) { S.draft.resist = S.draft.resist || { damage: [0,0,0], control: [], uncontrol: [], complete_immunity: 0 }; S.draft.resist.damage = S.draft.resist.damage || [0,0,0]; S.draft.resist.damage[i] = Math.max(0, Math.min(35, +v || 0)); },
  draftResistImm(v) {},
  draftResistStatus(kind, i, v) {
    S.draft.resist = S.draft.resist || { damage: [0, 0, 0], control: [], uncontrol: [], complete_immunity: 0 };
    const pairs = resistPairs(kind);
    pairs[i][0] = +v;
    S.draft.resist[kind] = pairs;
    renderEditorBody();
  },
  draftResistValue(kind, i, v) {
    S.draft.resist = S.draft.resist || { damage: [0, 0, 0], control: [], uncontrol: [], complete_immunity: 0 };
    const R = resistRulesCfg();
    const pairs = resistPairs(kind);
    pairs[i][1] = Math.max(R.base || 5, Math.min(R.panelMax || 55, +v || (R.base || 5)));
    S.draft.resist[kind] = pairs;
  },
  draftIns(i, v) {
    S.draft.inscriptions = S.draft.inscriptions || [0,0,0]; S.draft.inscriptions[i] = +v || 0;
    S.draft.gems = S.draft.gems || [null, null, null];
    if (!S.draft.inscriptions[i]) S.draft.gems[i] = null;
    else if (S.draft.gems[i]) { /* keep gem */ }
    renderEditorBody();
  },
  draftGemType(i, id) {
    S.draft.gems = S.draft.gems || [null, null, null];
    if (id === 'none') { S.draft.gems[i] = null; renderEditorBody(); return; }
    const g = S.gems.find(x => x.id === id);
    S.draft.gems[i] = { type_id: g.id, engineId: g.engineId, generation: g.generation, name: g.name, level: 1 };
    renderEditorBody();
  },
  draftGemLevel(i, lv) {
    if (!S.draft.gems || !S.draft.gems[i]) return;
    S.draft.gems[i].level = +lv || 1;
  },
  async applyDraft() {
    const status = $('#draft-status');
    const d = clone(S.draft);
    loading(true, '校验配置合法性…');
    const res = await call('validate_config', d.pet_id, d);
    loading(false);
    if (!res.ok) {
      if (status) { status.textContent = '校验未通过'; status.style.color = 'var(--red)'; }
      toast('配置非法：' + (res.errors || []).join('；'), 'err');
      return;
    }
    S.draft = res.config;
    applyDraftToTeam(); persist(); renderConfig();
    toast('配置已校验并应用', 'ok');
  },
  resetDraft() { renderEditor(); },
  async applyRecommend() {
    loading(true, '生成默认配置…');
    const cfg = await call('recommend_config', S.draft.pet_id);
    loading(false);
    if (cfg.error) { toast(cfg.error, 'err'); return; }
    S.draft = cfg; renderEditorBody(); toast('已套用默认配置（记得点“校验并应用”）', 'ok');
  },
  async recommendCurrent() {
    if (!S.draft) { toast('请先选择一只精灵', 'err'); return; }
    await UI.applyRecommend();
  },
  saveConfigNow() { persist(); toast('阵容已保存到本地', 'ok'); },

  // setup
  setSetup(k, v) { S.setup[k] = v; S.validation = null; renderBattle(); },
  async startBattle() {
    const st = S.setup;
    const sideOf = (k) => ({
      pets: clone(S.teams[k] || []),
      title_id: (S.teamSettings[k] || {}).title_id,
      suit_id: (S.teamSettings[k] || {}).suit_id,
    });
    const s1 = sideOf(st.side1Team), s2 = sideOf(st.side2Team);
    S.validation = null; S.bp = null; S.bpCtx = null; S.bpEdit = false; S.bpEditTarget = null;
    if (!s1.pets.length || !s2.pets.length) { toast('双方阵容都不能为空，请先到配置室添加精灵', 'err'); return; }
    loading(true, '正在逐只校验双方阵容…');
    const val = await call('validate_battle_teams', s1, s2);
    if (val.error) { loading(false); toast(val.error, 'err'); return; }
    if (!val.ok) {
      loading(false); S.validation = val; renderBattle();
      toast('对战前校验未通过：存在不合法精灵，已禁止开战', 'err'); return;
    }
    loading(true, '正在进入 BP 环节…');
    const res = await call('bp_start', s1, s2, { mode: st.mode, sub: st.sub, strat1: st.strat1, strat2: st.strat2 });
    loading(false);
    if (res.error) {
      if (res.validation) S.validation = res.validation;
      renderBattle(); toast(res.error, 'err'); return;
    }
    S.bp = res.bp;
    S.bpCtx = { s1, s2, meta: { mode: st.mode, sub: st.sub, strat1: st.strat1, strat2: st.strat2 } };
    switchView('battle'); renderBattle();
    toast(res.bp.phase === 'done' ? 'BP 已完成，请确认出战阵容' : 'BP 开始：请先禁用对方 3 只精灵', 'ok');
  },
  bpConsume(res) {
    if (!S.bp) return;
    if (res.error) { toast(res.error, 'err'); return; }
    S.bp = res; renderBattle();
    if (res.phase === 'done') toast('BP 已完成，请确认并开战', 'ok');
  },
  async bpBan(slot) {
    if (!S.bp || !S.bp.turn) return;
    const res = await call('bp_ban', S.bp.turn.side, slot);
    UI.bpConsume(res);
  },
  async bpPick(slot) {
    if (!S.bp || !S.bp.turn) return;
    const res = await call('bp_pick', S.bp.turn.side, slot);
    UI.bpConsume(res);
  },
  async bpAutoStep() {
    if (!S.bp) return;
    const res = await call('bp_auto_step', S.bp.turn ? S.bp.turn.side : null);
    UI.bpConsume(res);
  },
  bpEditStart() {
    if (!S.bp || S.bp.phase !== 'done') return;
    S.bpEdit = true;
    S.bpEditTarget = { side: 0, action: 'pick' };
    renderBattle();
  },
  bpEditStop() {
    if (!S.bp) return;
    const ok = (S.bp.sides || []).every(s => (s.picks || []).length === 6 && (s.bans || []).length === 3);
    if (!ok) { toast('请先把双方恢复为 3 禁 6 选，再退出调整', 'err'); return; }
    S.bpEdit = false; S.bpEditTarget = null;
    renderBattle();
  },
  bpSetEditTarget(side, action) {
    if (!S.bp || S.bp.phase !== 'done') return;
    S.bpEdit = true;
    S.bpEditTarget = { side: +side, action: String(action) };
    renderBattle();
  },
  async bpAdjust(side, action, slot) {
    if (!S.bp || S.bp.phase !== 'done') return;
    const res = await call('bp_adjust', side, action, slot);
    if (res.error) { toast(res.error, 'err'); return; }
    S.bp = res;
    renderBattle();
  },
  async bpReset() {
    await call('bp_reset');
    S.bp = null; S.bpCtx = null; S.bpEdit = false; S.bpEditTarget = null; S.validation = null; renderBattle();
  },
  async bpFight() {
    if (!S.bp || S.bp.phase !== 'done') return;
    loading(true, '正在生成出战阵容…');
    const fin = await call('bp_finish');
    if (fin.error) { loading(false); toast(fin.error, 'err'); return; }
    const meta = Object.assign({}, (S.bpCtx && S.bpCtx.meta) || {}, { bp: fin.bp_record });
    await UI.launchBattle(fin.side1, fin.side2, meta);
  },
  async launchBattle(s1, s2, meta) {
    const st = S.setup;
    const warnText = (ws) => (ws && ws.length) ? ws.join('；') : '';
    meta = Object.assign({ mode: st.mode, sub: st.sub }, meta || {});
    loading(true, '正在启动本地规则引擎…');
    if (st.mode === 'ai' && st.sub === 'auto') {
      const res = await call('run_ai_battle', s1, s2, st.strat1, st.strat2, Object.assign({ mode: 'ai', submode: 'auto' }, meta));
      loading(false);
      if (res.error) { toast(res.error, 'err'); return; }
      S.bp = null; S.bpCtx = null; S.bpEdit = false; S.bpEditTarget = null;
      S.live = { kind: 'auto', record: res.record, tape: res.record.tape, actions: res.record.actions, playIndex: 0, playing: true, filter: 'all' };
      switchView('battle'); renderBattle(); startTimer('live');
      if (warnText(res.warnings)) toast(warnText(res.warnings), 'err');
      toast('自动对战完成，正在回放', 'ok');
      refreshHistory();
    } else {
      const mode = st.mode === 'human' ? 'human' : 'ai';
      const res = await call('manual_start', s1, s2, mode, st.strat1, st.strat2, Object.assign({ mode, submode: mode === 'human' ? 'human' : 'sandbox' }, meta));
      loading(false);
      if (res.error) { toast(res.error, 'err'); return; }
      S.bp = null; S.bpCtx = null; S.bpEdit = false; S.bpEditTarget = null;
      S.live = { kind: 'manual', mode: st.mode === 'human' ? 'human' : 'sandbox', tape: [], actions: [], pendingInput: null, snapshot: null, done: false, record: null, filter: 'all' };
      UI.consumeManual(res);
      switchView('battle');
      if (warnText(res.warnings)) toast(warnText(res.warnings), 'err');
      toast(mode === 'human' ? '人机对战开始：你操作蓝方' : '手动沙盘开始：双方每一步可手动指定', 'ok');
    }
  },
  consumeManual(res) {
    if (!S.live) return;
    if (res.error) { toast(res.error, 'err'); return; }
    if (res.tape && res.tape.length) S.live.tape.push(...res.tape);
    if (res.actions && res.actions.length) S.live.actions.push(...res.actions);
    S.live.pendingInput = res.input || null;
    S.live.snapshot = res.snapshot || S.live.snapshot;
    S.live.done = !!res.done;
    if (res.done) S.live.record = res.record || null;
    renderBattle();
    if (res.done) refreshHistory();
  },
  async manualAct(cmd, at, idx) {
    loading(true, '引擎结算中…');
    const res = await call('manual_action', cmd, at, idx);
    loading(false);
    UI.consumeManual(res);
  },
  async manualAiStep() {
    loading(true, 'AI 代打本步…');
    const res = await call('manual_ai_step');
    loading(false);
    UI.consumeManual(res);
  },
  async stopManual() {
    await call('manual_stop');
    S.live = null; switchView('battle');
  },
  backToSetup() {
    stopTimer();
    if (S.live && S.live.kind === 'manual' && !S.live.done) call('manual_stop');
    S.live = null; switchView('battle');
  },
  openLiveReplay() {
    if (!S.live || !S.live.record) { toast('对局记录尚未生成', 'err'); return; }
    stopTimer();
    const rec = S.live.record;
    S.replay = { record: rec, playIndex: rec.tape.length - 1, playing: false, filter: 'all' };
    S.live = null; switchView('replay'); renderHistory(); renderReplay();
  },

  // auto playback
  autoPrev() { if (!S.live) return; stopTimer(); S.live.playing = false; S.live.playIndex = roundTargetIndex(S.live.record.tape || [], S.live.playIndex || 0, -1); renderBattle(); },
  autoNext() { if (!S.live) return; stopTimer(); S.live.playing = false; S.live.playIndex = roundTargetIndex(S.live.record.tape || [], S.live.playIndex || 0, 1); renderBattle(); },
  autoToggle() { stopTimer(); S.live.playing = !S.live.playing; if (S.live.playIndex >= (S.live.record.tape || []).length - 1) S.live.playIndex = 0; renderBattle(); if (S.live.playing) startTimer('live'); },
  autoSeekRound(v) { const rs = roundState(S.live.record.tape || [], S.live.playIndex || 0); const r = rs.rounds[+v || 0]; stopTimer(); S.live.playing = false; S.live.playIndex = r ? r.endIdx : 0; renderBattle(); },
  setSpeed(v) { S.speed = +v || 1; if (S.replay) renderReplay(); else renderBattle(); },

  // replay
  async reloadHistory() { await refreshHistory(); toast('已刷新对局记录', 'ok'); },
  async openReplay(id) { await openReplay(id); },
  async deleteReplay(id) {
    if (!id) return;
    if (!window.confirm('确定删除这条对局记录吗？删除后无法恢复。')) return;
    loading(true, '删除对局记录…');
    const res = await call('delete_battle', id);
    loading(false);
    if (res.error) { toast(res.error, 'err'); return; }
    if (S.replay && S.replay.record && S.replay.record.meta && S.replay.record.meta.id === id) {
      stopTimer();
      S.replay = null;
      renderReplay();
    }
    await refreshHistory();
    toast('已删除对局记录', 'ok');
  },
  repPrev() { if (!S.replay) return; stopTimer(); S.replay.playing = false; S.replay.playIndex = roundTargetIndex(S.replay.record.tape || [], S.replay.playIndex || 0, -1); renderReplay(); },
  repNext() { if (!S.replay) return; stopTimer(); S.replay.playing = false; S.replay.playIndex = roundTargetIndex(S.replay.record.tape || [], S.replay.playIndex || 0, 1); renderReplay(); },
  repToggle() { stopTimer(); S.replay.playing = !S.replay.playing; if (S.replay.playIndex >= (S.replay.record.tape || []).length - 1) S.replay.playIndex = 0; renderReplay(); if (S.replay.playing) startTimer('replay'); },
  repSeekRound(v) { const rs = roundState(S.replay.record.tape || [], S.replay.playIndex || 0); const r = rs.rounds[+v || 0]; stopTimer(); S.replay.playing = false; S.replay.playIndex = r ? r.endIdx : 0; renderReplay(); },
  setLogFilter(k) { if (!S.replay) return; S.replay.filter = k; renderReplay(); },
};
window.UI = UI;

if (window.pywebview && window.pywebview.api) init();
window.addEventListener('pywebviewready', init);
// 浏览器直接打开预览时，允许用户手动注入 api 做离线测试
if (!window.pywebview && !window.__COMBO_TEST__) {
  setTimeout(() => { if (!booted) { loading(false); $('#top-sub').textContent = '请启动 ComboSeer.exe 使用完整功能'; } }, 1200);
}
