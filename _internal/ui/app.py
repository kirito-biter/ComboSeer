"""ComboSeer desktop shell: local config room, battle room and replay room.

Offline only. The Python side owns validation, engine sessions, AI heuristic
choice and saved battle records; the webview front-end is pure HTML/CSS/JS.
"""
from __future__ import annotations

import json
import os
import random
import re
import shutil
import socket
import sys
import threading
import time
import traceback
from pathlib import Path

if getattr(sys, "frozen", False):
    ROOT = Path(sys._MEIPASS)
    UI_DIR = ROOT / "ui"
else:
    UI_DIR = Path(__file__).resolve().parent
    ROOT = UI_DIR.parent

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from core.config_adapter import to_engine_battle
from core.deepsee_adapter import DeepSeeError, DeepSeeSession, MODEL_FOR_STRATEGY, WEIGHT_STRATEGIES
from core.bp import BpSession, BAN_COUNT, PICK_COUNT, TEAM_SIZE
from core.engine_client import (
    ACTION_CHOOSE_PET,
    ACTION_NONE,
    ACTION_SELECT_SKILL,
    ACTION_USE_MEDICINE,
    CMD_BATTLE_OVER,
    CMD_CHOOSE_PET,
    CMD_ERROR,
    CMD_INPUT_REQUIRED,
    CMD_ROOM_INFO,
    CMD_SELECT_SKILL,
    CMD_TAPE,
    SimServerProcess,
    default_action,
    pack_action,
)
from core.validation import (
    ALLOWED_SUITS,
    ALLOWED_TITLES,
    ANOMALY_RESIST_BASE,
    ANOMALY_RESIST_BUDGET,
    ANOMALY_RESIST_FULL_BONUS,
    ANOMALY_RESIST_PANEL_MAX,
    ANOMALY_RESIST_RAW_MAX,
    CONTROL_RESIST_POOL,
    DEFAULT_CONTROL_RESIST,
    DEFAULT_SUIT_ID,
    DEFAULT_TITLE_ID,
    DEFAULT_UNCONTROL_RESIST,
    RESIST_COST_TABLE,
    SPECIAL_DAMAGE_RESIST,
    STATUS_NAMES,
    UNCONTROL_RESIST_POOL,
    SeerRules,
    default_pet_config,
)

DATA_DIR = ROOT / "data"
ENGINE_DIR = ROOT / "engine"
DB_PATH = ENGINE_DIR / "scripts" / "data" / "processed" / "seer_unity.sqlite"
COVERAGE_PATH = DATA_DIR / "coverage_matrix.json"
GEMS_PATH = DATA_DIR / "gems.json"
STONES_PATH = DATA_DIR / "skill_stones.json"
ENGINE_EXE = ENGINE_DIR / "sim_server.exe"

# 本地数据放在软件相对目录 userdata/ 下（打包后在 exe 同级目录），便携可读；
# 可用 COMBOSEER_USER_DIR 覆盖（测试隔离用）。
APP_DIR = Path(sys.executable).resolve().parent if getattr(sys, "frozen", False) else ROOT
USER_DIR = Path(os.environ.get("COMBOSEER_USER_DIR") or (APP_DIR / "userdata"))
LIBRARY_PATH = USER_DIR / "library.json"
BATTLES_DIR = USER_DIR / "battles"
_LOCAL_DIR = (USER_DIR if os.environ.get("COMBOSEER_USER_DIR")
              else Path(os.environ.get("LOCALAPPDATA") or str(Path.home())) / "ComboSeer")
LEGACY_LIBRARY_PATH = _LOCAL_DIR / "library.json"
BACKUP_LIBRARY_PATH = _LOCAL_DIR / "library.backup.json"
MAX_TEAM_SLOTS = 12
MAX_SAVED_TEAMS = 50
ENGINE_PARTY_LIMIT = 6

TYPE_NAMES = {
    1: "草", 2: "水", 3: "火", 4: "飞行", 5: "电", 6: "地面", 7: "机械", 8: "普通",
    9: "冰", 10: "超能", 11: "战斗", 12: "光", 13: "暗影", 14: "神秘", 15: "龙",
    16: "圣灵", 17: "次元", 18: "远古", 19: "邪灵", 20: "自然", 21: "王", 22: "混沌",
    23: "神灵", 24: "虚空", 25: "轮回", 26: "虫",
}
STATUSES = [
    [0, "麻痹"], [1, "中毒"], [2, "烧伤"], [5, "冻伤"], [6, "害怕"], [7, "疲惫"], [8, "睡眠"],
    [10, "混乱"], [11, "衰弱"], [16, "流血"], [20, "失明"], [22, "焚烬"], [27, "感染"],
    [28, "束缚"], [29, "失神"], [30, "沉默"],
]
STAT_NAMES = ["攻击", "防御", "特攻", "特防", "速度", "体力"]


def free_port() -> int:
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p


def safe_json(obj):
    return json.loads(json.dumps(obj, ensure_ascii=False, default=str))


def _battle_path(bid):
    """Return a safe battle JSON path inside BATTLES_DIR, or None for an invalid id."""
    bid = str(bid or "").strip()
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,100}", bid):
        return None
    base = BATTLES_DIR.resolve()
    path = (base / f"{bid}.json").resolve()
    if path.parent != base:
        return None
    return path


_OLD_CONTROL_RESIST = {(7, 18), (6, 55), (0, 10)}
_OLD_UNCONTROL_IDS = {16, 30, 28}


def _upgrade_legacy_resist(cfg):
    """旧版固定抗性（控制 18/55/10、非控 5/5/5、complete=0）迁移为新面板口径。"""
    if not isinstance(cfg, dict):
        return cfg
    r = cfg.get("resist")
    if not isinstance(r, dict) or int(r.get("complete_immunity") or 0) != 0:
        return cfg
    ctrl = r.get("control") or []
    unc = r.get("uncontrol") or []
    try:
        ctrl_pairs = {(int(a), int(b)) for a, b in ctrl}
        unc_ids = {int(a) for a, _ in unc}
        unc_vals = [int(b) for _, b in unc]
    except Exception:
        return cfg
    if ctrl_pairs == _OLD_CONTROL_RESIST and unc_ids == _OLD_UNCONTROL_IDS and unc_vals == [5, 5, 5]:
        r["uncontrol"] = [[int(a), 10] for a, _ in unc]
        r["complete_immunity"] = 5
    return cfg


def _make_ai_session(strategy, player, meta, battle_id):
    model = MODEL_FOR_STRATEGY.get(strategy)
    if not model:
        return None
    settings = (meta or {}).get("team_settings") or {}
    own = settings.get("side1" if player == 0 else "side2") or {}
    foe = settings.get("side1" if player == 1 else "side2") or {}
    return DeepSeeSession(
        model, player,
        own.get("title_id", 0), own.get("suit_id", 0), battle_id,
        foe.get("title_id"), foe.get("suit_id"),
    )


class ManualSession:
    """One interactive solo engine connection, driven step by step by webview."""

    def __init__(self, api, battle, auto_players, strategies, meta):
        self.api = api
        self.battle = battle
        self.auto_players = set(auto_players)
        self.strategies = dict(strategies)
        self.meta = dict(meta)
        self.proc = None
        self.client = None
        self.pending = None
        self.tape = []
        self.snapshots = []
        self.actions = []
        self.sent_tape = 0
        self.sent_actions = 0
        self.frames = 0
        self.done = False
        self.record = None
        self.port = free_port()
        self.advisors = {}
        self.ai_warnings = []

    def start(self):
        self.proc = SimServerProcess(ENGINE_EXE, ENGINE_DIR, port=self.port)
        self.proc.__enter__()
        self.client = self.proc.connect()
        self.client.sock.settimeout(30)
        self.client.hello()
        self.client.init_battle(
            self.battle["side1"], self.battle["side2"], equip=self.battle["equip"],
            medicines=self.battle.get("medicines"), pvp=True
        )
        for player in sorted(self.auto_players):
            strat = self.strategies.get(player, "normal")
            if len(self.battle["side1" if player == 0 else "side2"]) != 6:
                continue
            sess = _make_ai_session(strat, player, self.meta, self.meta.get("id"))
            if sess is None:
                continue
            try:
                sess.start_async()
                sess.ensure_ready()
            except DeepSeeError as exc:
                sess.close()
                self.close()
                raise DeepSeeError(f"{'蓝方' if player == 0 else '红方'}策略模型加载失败：{exc}") from exc
            self.advisors[player] = sess

    def _choose_action(self, doc, player):
        strat = self.strategies.get(player, "normal")
        sess = self.advisors.get(player)
        if sess is not None:
            try:
                mapped = sess.choose(doc)
                if mapped is not None:
                    return mapped
            except Exception as exc:
                if not self.ai_warnings:
                    self.ai_warnings.append(
                        f"{'蓝方' if player == 0 else '红方'}策略模型出错，已回退启发式：{exc}"
                    )
                traceback.print_exc()
        return choose_ai_action(doc, strat if strat not in WEIGHT_STRATEGIES else "hard", self.api.rules)

    def close(self):
        for sess in self.advisors.values():
            try:
                sess.close()
            except Exception:
                pass
        self.advisors.clear()
        if self.client:
            self.client.close()
            self.client = None
        if self.proc:
            try:
                self.proc.__exit__(None, None, None)
            except Exception:
                pass
            self.proc = None

    def _step(self):
        """Advance until an input for a non-auto player or battle over."""
        while not self.done:
            self.frames += 1
            if self.frames > 30000:
                self.done = True
                self.record = self._make_record(None, "error", "frame_limit")
                return
            cmd, _uuid, payload = self.client.recv()
            if cmd == CMD_ERROR:
                self.done = True
                self.record = self._make_record(None, "error", payload.decode("utf-8", "replace"))
                return
            if not payload:
                continue
            try:
                doc = json.loads(payload.decode("utf-8"))
            except Exception:
                continue
            if doc.get("match"):
                self.client.match = doc.get("match", self.client.match)
            if cmd == CMD_TAPE:
                self.tape.extend(doc.get("samples") or [])
            elif cmd == CMD_INPUT_REQUIRED:
                if "snapshot" in doc:
                    self.snapshots.append(doc["snapshot"])
                player = int(doc.get("player", 0))
                if player in self.auto_players:
                    action = self._choose_action(doc, player)
                    self._record_action(player, doc, action)
                    self.client.send(action[0], pack_action(player, action[1], action[2]), self.client.match)
                    continue
                self.pending = doc
                return
            elif cmd == CMD_BATTLE_OVER:
                self.done = True
                self.pending = None
                self.record = self._make_record(doc, doc.get("winner"), doc.get("reason"))
                self.close()
                return
            elif cmd == CMD_ROOM_INFO:
                continue

    def _record_action(self, player, doc, action):
        self.actions.append({
            "round": doc.get("round", 0),
            "player": player,
            "cmd": action[0],
            "type": action[1],
            "index": action[2],
            "label": action_label(action, doc, self.api.rules),
        })

    def advance(self):
        self._step()
        delta = self.tape[self.sent_tape:]
        self.sent_tape = len(self.tape)
        delta_actions = self.actions[self.sent_actions:]
        self.sent_actions = len(self.actions)
        if self.done:
            return {"done": True, "tape": delta, "actions": delta_actions, "record": self.record}
        return {"done": False, "tape": delta, "actions": delta_actions, "input": self.pending,
                "snapshot": self.pending.get("snapshot") if self.pending else None}

    def act(self, cmd, at, idx):
        if self.done or not self.pending or not self.client:
            return {"done": self.done, "error": "当前没有等待中的输入", "record": self.record}
        player = int(self.pending.get("player", 0))
        action = (int(cmd), int(at), int(idx))
        self._record_action(player, self.pending, action)
        self.pending = None
        self.client.send(action[0], pack_action(player, action[1], action[2]), self.client.match)
        return self.advance()

    def ai_step(self):
        if self.done or not self.pending or not self.client:
            return {"done": self.done, "error": "当前没有等待中的输入", "record": self.record}
        player = int(self.pending.get("player", 0))
        action = self._choose_action(self.pending, player)
        self._record_action(player, self.pending, action)
        self.pending = None
        self.client.send(action[0], pack_action(player, action[1], action[2]), self.client.match)
        return self.advance()

    def _make_record(self, over_doc, winner, reason):
        meta = dict(self.meta)
        if self.ai_warnings:
            existing = list(meta.get("warnings") or [])
            meta["warnings"] = existing + [w for w in self.ai_warnings if w not in existing]
        meta.update({
            "id": meta.get("id") or f"b{int(time.time() * 1000)}",
            "created": time.strftime("%Y-%m-%d %H:%M:%S"),
            "winner": winner,
            "reason": reason,
            "round": (over_doc or {}).get("round", (self.snapshots[-1].get("round") if self.snapshots else 0)),
        })
        record = {
            "meta": safe_json(meta),
            "tape": safe_json(self.tape),
            "snapshots": safe_json(self.snapshots),
            "final": safe_json((over_doc or {}).get("snapshot")),
            "actions": safe_json(self.actions),
        }
        saved = self.api._save_battle(record)
        record["meta"] = saved["meta"]
        return record


def action_label(action, doc, rules=None):
    cmd, at, idx = action
    snap = doc.get("snapshot") or {}
    player = int(doc.get("player", 0))
    side_name = "蓝方" if player == 0 else "红方"
    snap_player = snap.get(f"player{player}") or {}
    active_name = (snap_player.get("pet") or {}).get("name") or ""
    who = f"{side_name} {active_name}".strip() if active_name else side_name
    if at == ACTION_SELECT_SKILL:
        legal = doc.get("legal") or {}
        for sk in legal.get("skills") or []:
            if int(sk.get("index", -1)) == idx:
                return f"{who} 使用 {sk.get('name', '技能')}"
        return f"{who} 使用技能 #{idx}"
    if at == ACTION_CHOOSE_PET:
        for p in (doc.get("legal") or {}).get("pets") or []:
            if int(p.get("slot", -1)) == idx:
                return f"{who} 切换至 {p.get('name', '精灵')}"
        return f"{who} 切换精灵 #{idx}"
    if at == ACTION_USE_MEDICINE:
        for m in (doc.get("legal") or {}).get("medicines") or []:
            if int(m.get("index", -1)) == idx:
                return f"{who} 使用 {m.get('name', '药剂')}"
        return f"{who} 使用药剂 #{idx}"
    if at == ACTION_NONE:
        return f"{who} 本回合待机"
    return f"{who} 行动 {at}:{idx}"


def choose_ai_action(doc, strategy, rules):
    """启发式出招。入门(easy)使用原高手(hard)启发式；权重策略由 DeepSeeSession 处理。"""
    legal = doc.get("legal") or {}
    player = int(doc.get("player", 0))
    if strategy == "easy":
        strategy = "hard"
    if legal.get("mustChoosePet"):
        best, best_score = None, -1
        for p in legal.get("pets") or []:
            if not p.get("usable") or p.get("onStage"):
                continue
            score = int(p.get("hp", 0))
            if score > best_score:
                best, best_score = int(p["slot"]), score
        return CMD_CHOOSE_PET, ACTION_CHOOSE_PET, (0 if best is None else best)
    usable = [sk for sk in legal.get("skills") or [] if sk.get("usable")]
    if not usable:
        if legal.get("canSkip"):
            return CMD_SELECT_SKILL, ACTION_NONE, 0
        return default_action(doc)
    # 前四个技能槽优先：当前引擎的部分第五技能复合效果仍不稳定，AI 自动对局先避开第五技能。
    usable_core = [sk for sk in usable if int(sk.get("index", 0)) < 4] or usable
    if strategy == "easy":
        return CMD_SELECT_SKILL, ACTION_SELECT_SKILL, int(usable[0]["index"])

    pid = None
    try:
        pid = int(doc["snapshot"][f"player{player}"]["pet"]["id"])
    except Exception:
        pass
    move_meta = {}
    if rules is not None and pid in rules.pets:
        for m in rules.pets[pid].get("moves", []):
            move_meta[int(m["id"])] = m

    def score(sk):
        m = move_meta.get(int(sk.get("id", 0)), {})
        power = float(m.get("power") or 0)
        cat = int(m.get("category") or 4)
        pp = int(sk.get("pp") or 0)
        # category 1=物理 2=特殊 4=属性；normal/hard 都优先本攻高威力，hard 更偏向稳定 pp。
        if strategy == "hard":
            return power * (1.0 + min(pp, 10) * 0.015) + (5 if cat in (1, 2) else 0)
        return power + (1 if cat in (1, 2) else 0)

    pick = max(usable_core, key=score)
    # hard: 血量低于 35% 且能换人时，优先换一只健康队友。
    if strategy == "hard":
        try:
            me = doc["snapshot"][f"player{player}"]
            hp, mx = int(me["pet"]["hp"]), max(1, int(me["pet"]["maxHp"]))
            if hp * 100 < mx * 35:
                bench = [p for p in legal.get("pets") or [] if p.get("usable") and not p.get("onStage")]
                if bench:
                    best = max(bench, key=lambda p: int(p.get("hp", 0)))
                    return CMD_SELECT_SKILL, ACTION_CHOOSE_PET, int(best["slot"])
        except Exception:
            pass
    return CMD_SELECT_SKILL, ACTION_SELECT_SKILL, int(pick["index"])


class Api:
    def __init__(self):
        USER_DIR.mkdir(parents=True, exist_ok=True)
        BATTLES_DIR.mkdir(parents=True, exist_ok=True)
        self.rules = SeerRules(DB_PATH, COVERAGE_PATH, GEMS_PATH)
        self._ins_names = {int(r["id"]): r["name"] for r in self.rules.con.execute("SELECT id,name FROM mintmark")}
        self._types = {int(r["id"]): r["cn"] for r in self.rules.con.execute("SELECT id,cn FROM skill_types")} if self._has_table("skill_types") else {}
        self.manual: ManualSession | None = None
        self.bp: BpSession | None = None
        self._bp_meta: dict = {}
        self._cache = {}
        self._load_library()

    def _has_table(self, name):
        return self.rules.con.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name=?", (name,)).fetchone() is not None

    # ---------------- persistence ----------------
    @staticmethod
    def _default_team_settings():
        return {"title_id": DEFAULT_TITLE_ID, "suit_id": DEFAULT_SUIT_ID}

    def _write_library(self):
        USER_DIR.mkdir(parents=True, exist_ok=True)
        text = json.dumps(self.library, ensure_ascii=False, indent=1)
        LIBRARY_PATH.write_text(text, encoding="utf-8")
        # 双写一份到 LocalAppData，防止打包清理或误删 exe 同级 userdata 时丢失存档。
        try:
            BACKUP_LIBRARY_PATH.parent.mkdir(parents=True, exist_ok=True)
            BACKUP_LIBRARY_PATH.write_text(text, encoding="utf-8")
        except Exception:
            traceback.print_exc()

    def _load_library(self):
        data = {}
        for candidate in (LIBRARY_PATH, BACKUP_LIBRARY_PATH, LEGACY_LIBRARY_PATH):
            if not candidate.exists():
                continue
            try:
                data = json.loads(candidate.read_text(encoding="utf-8"))
                break
            except Exception:
                data = {}
        teams_in = data.get("teams") or {}
        teams = {
            "A": list(teams_in.get("A") or [])[:MAX_TEAM_SLOTS],
            "B": list(teams_in.get("B") or [])[:MAX_TEAM_SLOTS],
        }
        ts_in = data.get("team_settings") or {}
        team_settings = {}
        for key in ("A", "B"):
            raw = ts_in.get(key) or {}
            if isinstance(raw, dict):
                ts, errs = self.rules.validate_team_settings(
                    raw.get("title_id", DEFAULT_TITLE_ID), raw.get("suit_id", DEFAULT_SUIT_ID)
                )
                team_settings[key] = ts if not errs else self._default_team_settings()
            else:
                team_settings[key] = self._default_team_settings()
        custom_pets = data.get("custom_pets") or {}
        if not isinstance(custom_pets, dict):
            custom_pets = {}
        saved_in = data.get("saved_teams")
        if isinstance(saved_in, dict):
            saved_in = list(saved_in.values())
        if not isinstance(saved_in, list):
            saved_in = []
        saved_teams = [x for x in saved_in if isinstance(x, dict)][:MAX_SAVED_TEAMS]
        for key in ("A", "B"):
            teams[key] = [_upgrade_legacy_resist(c) for c in teams[key]]
        custom_pets = {k: _upgrade_legacy_resist(v) for k, v in custom_pets.items()}
        for preset in saved_teams:
            if isinstance(preset.get("pets"), list):
                preset["pets"] = [_upgrade_legacy_resist(c) for c in preset["pets"]]
        self.library = {
            "teams": teams,
            "team_settings": team_settings,
            "custom_pets": custom_pets,
            "saved_teams": saved_teams,
            "settings": data.get("settings") or {},
        }

    def save_library(self, payload):
        try:
            payload = payload or {}
            teams = payload.get("teams") or self.library["teams"]
            teams_new = {
                "A": list(teams.get("A") or [])[:MAX_TEAM_SLOTS],
                "B": list(teams.get("B") or [])[:MAX_TEAM_SLOTS],
            }
            ts_new = dict(self.library.get("team_settings") or {})
            if isinstance(payload.get("team_settings"), dict):
                for key in ("A", "B"):
                    raw = payload["team_settings"].get(key)
                    if isinstance(raw, dict):
                        ts, errs = self.rules.validate_team_settings(
                            raw.get("title_id", DEFAULT_TITLE_ID), raw.get("suit_id", DEFAULT_SUIT_ID)
                        )
                        if errs:
                            return {"error": "；".join(errs)}
                        ts_new[key] = ts
            settings = payload.get("settings")
            data = dict(self.library)
            data.update({
                "teams": teams_new,
                "team_settings": ts_new,
                "settings": settings if settings is not None else self.library.get("settings", {}),
            })
            self.library = data
            self._write_library()
            return {"ok": True, "library": self.library}
        except Exception as e:
            return {"error": str(e)}

    def save_custom_pet(self, cfg):
        """每只精灵最多保存 1 份客制化配置（同 pet_id 覆盖旧的）。"""
        try:
            pid = int((cfg or {}).get("pet_id") or 0)
            norm, errs = self.rules.validate_pet_config(pid, cfg)
            if errs:
                return {"error": "；".join(errs)}
            self.library.setdefault("custom_pets", {})[str(pid)] = norm
            self._write_library()
            return {"ok": True, "config": norm, "custom_pets": self.library["custom_pets"]}
        except Exception as e:
            return {"error": str(e)}

    def delete_custom_pet(self, pet_id):
        self.library.setdefault("custom_pets", {}).pop(str(int(pet_id)), None)
        self._write_library()
        return {"ok": True, "custom_pets": self.library["custom_pets"]}

    def save_team_preset(self, name, pets, title_id=None, suit_id=None):
        """保存客制化阵容（含队伍称号/套装），最多 50 个；同名覆盖。"""
        try:
            name = str(name or "").strip()
            if not name:
                return {"error": "阵容名称不能为空"}
            side, errs = self._prepare_side({"pets": pets, "title_id": title_id, "suit_id": suit_id}, for_battle=False)
            if errs:
                return {"error": "；".join(errs)}
            saved = self.library.setdefault("saved_teams", [])
            existing = next((x for x in saved if x.get("name") == name), None)
            if existing is None and len(saved) >= MAX_SAVED_TEAMS:
                return {"error": f"最多保存 {MAX_SAVED_TEAMS} 套客制化阵容，请先删除旧阵容"}
            entry = {
                "id": existing.get("id") if existing else f"t{int(time.time() * 1000)}",
                "name": name,
                "created": time.strftime("%Y-%m-%d %H:%M:%S"),
                "title_id": side["title_id"],
                "suit_id": side["suit_id"],
                "pets": side["pets"],
            }
            if existing is not None:
                saved[saved.index(existing)] = entry
            else:
                saved.append(entry)
            self._write_library()
            return {"ok": True, "saved_teams": saved}
        except Exception as e:
            return {"error": str(e)}

    def delete_team_preset(self, preset_id):
        saved = self.library.setdefault("saved_teams", [])
        self.library["saved_teams"] = [x for x in saved if x.get("id") != preset_id]
        self._write_library()
        return {"ok": True, "saved_teams": self.library["saved_teams"]}

    # ---------------- bootstrap / options ----------------
    def bootstrap(self):
        pets = []
        for pid in sorted(self.rules.roster):
            p = self.rules.pets[pid]
            pets.append({
                "id": pid, "name": p.get("name", str(pid)), "types": p.get("types") or [],
                "typeNames": [TYPE_NAMES.get(int(t), str(t)) for t in (p.get("types") or [])],
                "ivDefault": self.rules.default_iv(pid),
                "portrait": f"assets/portraits/{pid}.webp",
                "soul": p.get("soul_mark"),
                "moveCount": p.get("skill_pool", {}).get("total", 0),
            })
        natures = [{"id": int(k), "name": v.get("name", f"性格 {k}")} for k, v in sorted(self.rules.natures.items())]
        natures.insert(0, {"id": -1, "name": "无性格（中性）"})
        traits = []
        for k, v in sorted(self.rules.traits.items()):
            desc = v.get("desc") or f"特性 {k}"
            intro = v.get("intro") or ""
            traits.append({"id": int(k), "name": f"{desc} · {intro}" if intro else desc})
        traits.insert(0, {"id": 0, "name": "不带通用特性"})
        titles = [{"id": int(tid), "name": name} for tid, name in ALLOWED_TITLES.items()]
        suits = [{"id": int(sid), "name": name} for sid, name in ALLOWED_SUITS.items()]
        gems = json.loads(GEMS_PATH.read_text(encoding="utf-8"))["types"]
        gem_opts = [{"id": "none", "name": "无宝石", "engineId": 0, "generation": 0, "levels": []}]
        for g in gems:
            gem_opts.append({"id": g["id"], "name": g["name"], "engineId": g["engineId"],
                             "generation": g["generation"], "levels": list(range(1, 11 if g["generation"] == 1 else 6)),
                             "effect": g.get("effect", "")})
        stone_opts = [{"id": st["id"], "name": st.get("name", f"技能石 {st['id']}"),
                       "element": st.get("element", ""), "grade": st.get("grade", ""),
                       "power": int(st.get("power") or 0), "max_pp": int(st.get("max_pp") or 0)}
                      for st in sorted(self.rules.stones.values(), key=lambda x: int(x["id"]))]
        resist_rules = {
            "control": [{"id": sid, "name": STATUS_NAMES.get(sid, str(sid)), "value": val}
                        for sid, val in DEFAULT_CONTROL_RESIST],
            "uncontrol": [{"id": sid, "name": STATUS_NAMES.get(sid, str(sid)), "value": val}
                          for sid, val in DEFAULT_UNCONTROL_RESIST],
            "controlPool": [{"id": sid, "name": STATUS_NAMES.get(sid, str(sid))} for sid in CONTROL_RESIST_POOL],
            "uncontrolPool": [{"id": sid, "name": STATUS_NAMES.get(sid, str(sid))} for sid in UNCONTROL_RESIST_POOL],
            "costTable": [list(row) for row in RESIST_COST_TABLE],
            "base": ANOMALY_RESIST_BASE,
            "rawMax": ANOMALY_RESIST_RAW_MAX,
            "panelMax": ANOMALY_RESIST_PANEL_MAX,
            "budget": ANOMALY_RESIST_BUDGET,
            "fullBonus": ANOMALY_RESIST_FULL_BONUS,
        }
        return safe_json({
            "pets": pets, "natures": natures, "traits": traits, "titles": titles,
            "suits": suits, "gems": gem_opts, "skillStones": stone_opts,
            "statuses": [[sid, STATUS_NAMES[sid]] for sid in sorted(STATUS_NAMES)], "statNames": STAT_NAMES, "resistRules": resist_rules,
            "teamDefaults": self._default_team_settings(),
            "limits": {"teamSlots": MAX_TEAM_SLOTS, "savedTeams": MAX_SAVED_TEAMS, "engineParty": ENGINE_PARTY_LIMIT,
                       "bp": {"teamSize": TEAM_SIZE, "ban": BAN_COUNT, "pick": PICK_COUNT}},
            "library": self.library, "dataDirs": {"user": str(USER_DIR), "library": str(LIBRARY_PATH)},
            "rosterCount": len(pets), "typeNames": TYPE_NAMES,
        })

    def get_pet_options(self, pet_id, oracle_on=None):
        pid0 = int(pet_id)
        key = (pid0, bool(oracle_on))
        if key in self._cache:
            return safe_json(self._cache[key])
        pid = int(pet_id)
        if pid not in self.rules.pets:
            return {"error": f"精灵 {pid} 不在注册名单"}
        p = self.rules.pets[pid]
        # 可神谕精灵强制开启神谕；保留参数仅为兼容旧调用。
        oracle_on = self.rules.has_oracle(pid)
        moves = []
        for m in p.get("moves", []):
            srcs = list(m.get("sources") or [])
            meta = self.rules.move_meta(int(m["id"])) or {}
            moves.append({
                "id": int(m["id"]), "name": m.get("name", str(m["id"])),
                "type": int(m.get("type") or 0), "typeName": self._types.get(int(m.get("type") or 0), TYPE_NAMES.get(int(m.get("type") or 0), "")),
                "category": int(m.get("category") or 4), "power": int(m.get("power") or 0),
                "accuracy": int(m.get("accuracy") or 0), "pp": int(m.get("pp") or 0),
                "priority": int(meta.get("priority") or 0),
                "sources": srcs, "effects": m.get("effects") or [],
            })
        legal_ins = []
        for i in sorted(self.rules.legal_inscriptions(pid)):
            legal_ins.append({"id": i, "name": self._ins_names.get(i, f"刻印 {i}")})
        out = {"pet": {"id": pid, "name": p.get("name", ""), "types": p.get("types") or [],
                       "typeNames": [TYPE_NAMES.get(int(t), str(t)) for t in (p.get("types") or [])],
                       "portrait": f"assets/portraits/{pid}.webp", "ivDefault": self.rules.default_iv(pid),
                       "role": "物攻类" if self.rules.is_physical(pid) else "特攻类",
                       "hasOracle": oracle_on},
               "moves": moves, "inscriptions": legal_ins,
               "recommended": self._recommend(pid)}
        self._cache[key] = out
        return safe_json(out)

    def _recommend(self, pid):
        pid = int(pid)
        if pid not in self.rules.roster:
            return {"error": f"精灵 {pid} 不在注册名单"}
        cfg = default_pet_config(self.rules, pid)
        # 保留既有推荐学习力：物攻 252攻击/252速度/6体力，特攻 252特攻/252速度/6体力
        cfg["ev"] = [252, 0, 0, 0, 252, 6] if self.rules.is_physical(pid) else [0, 252, 0, 0, 252, 6]
        norm, errs = self.rules.validate_pet_config(pid, cfg)
        if errs:
            return {"error": f"默认配置校验失败：{'；'.join(errs)}"}
        return norm

    def recommend_config(self, pet_id):
        return safe_json(self._recommend(int(pet_id)))

    def validate_config(self, pet_id, cfg):
        cfg2 = dict(cfg or {})
        # UI 上宝石/技能字段已是 normalized 风格；直接交给规则层
        norm, errs = self.rules.validate_pet_config(int(pet_id), cfg2)
        return safe_json({"ok": not errs, "config": norm, "errors": errs})

    # ---------------- battle adapters ----------------
    def _prepare_side(self, team, for_battle=True):
        """Normalize one side: {pets, title_id, suit_id} or a legacy list of pet configs."""
        if isinstance(team, dict):
            pets_in = team.get("pets") or team.get("lineup") or []
            title_in = team.get("title_id")
            suit_in = team.get("suit_id")
            if title_in is None:
                title_in = DEFAULT_TITLE_ID
            if suit_in is None:
                suit_in = DEFAULT_SUIT_ID
        else:
            pets_in = team
            title_in = DEFAULT_TITLE_ID
            suit_in = DEFAULT_SUIT_ID
        if not isinstance(pets_in, list) or not pets_in:
            return None, ["阵容为空"]
        if len(pets_in) > MAX_TEAM_SLOTS:
            return None, [f"阵容最多 {MAX_TEAM_SLOTS} 只精灵"]
        settings, errs = self.rules.validate_team_settings(title_in, suit_in)
        if errs:
            return None, errs
        out, errors = [], []
        for cfg in pets_in:
            if not isinstance(cfg, dict):
                errors.append("精灵配置格式非法")
                continue
            pid = int(cfg.get("pet_id") or 0)
            norm, e = self.rules.validate_pet_config(pid, cfg)
            if e:
                errors.extend([f"{cfg.get('name') or pid}: {x}" for x in e])
            out.append(norm)
        if errors:
            return None, errors
        return {
            "pets": out,
            "title_id": settings["title_id"],
            "suit_id": settings["suit_id"],
        }, []

    # ---------------- pre-battle validation / BP ----------------
    def _validate_side_detail(self, team, label):
        """逐只校验整队，返回可直接展示给用户的不合法精灵清单（含具体原因）。"""
        result = {"label": label, "team_errors": [], "invalid_pets": [], "valid": False}
        if isinstance(team, dict):
            pets_in = team.get("pets") or team.get("lineup") or []
            title_in = team.get("title_id", DEFAULT_TITLE_ID)
            suit_in = team.get("suit_id", DEFAULT_SUIT_ID)
        else:
            pets_in = team
            title_in = DEFAULT_TITLE_ID
            suit_in = DEFAULT_SUIT_ID
        if not isinstance(pets_in, list) or not pets_in:
            result["team_errors"].append("阵容为空")
            return result
        if len(pets_in) > MAX_TEAM_SLOTS:
            result["team_errors"].append(f"阵容超过 {MAX_TEAM_SLOTS} 只精灵")
        if len(pets_in) != TEAM_SIZE:
            result["team_errors"].append(
                f"BP 规则要求携带 {TEAM_SIZE} 只精灵，当前只有 {len(pets_in)} 只（还需补齐 {max(0, TEAM_SIZE - len(pets_in))} 只）"
            )
        _settings, serrs = self.rules.validate_team_settings(title_in, suit_in)
        result["team_errors"].extend(serrs or [])
        for i, cfg in enumerate(pets_in):
            slot = i + 1
            if not isinstance(cfg, dict):
                result["invalid_pets"].append({"slot": slot, "pet_id": 0, "name": f"槽位 {slot}", "errors": ["精灵配置格式非法"]})
                continue
            try:
                pid = int(cfg.get("pet_id") or 0)
            except Exception:
                pid = 0
            name = str(cfg.get("name") or self.rules.pets.get(pid, {}).get("name") or (f"#{pid}" if pid else f"槽位 {slot}"))
            if pid not in self.rules.roster:
                result["invalid_pets"].append({"slot": slot, "pet_id": pid, "name": name, "errors": [f"精灵 {pid} 不在已注册的 {len(self.rules.roster)} 只名单中"]})
                continue
            _norm, errs = self.rules.validate_pet_config(pid, cfg)
            if errs:
                result["invalid_pets"].append({"slot": slot, "pet_id": pid, "name": name, "errors": list(errs)})
        result["valid"] = not result["team_errors"] and not result["invalid_pets"]
        return result

    def validate_battle_teams(self, side1, side2):
        v1 = self._validate_side_detail(side1, "蓝方")
        v2 = self._validate_side_detail(side2, "红方")
        ok = v1["valid"] and v2["valid"]
        return safe_json({
            "ok": ok,
            "sides": {"side1": v1, "side2": v2},
            "summary": "双方阵容全部合法，可以进入 BP" if ok else "存在不合法精灵或阵容问题，禁止开战",
        })

    def bp_start(self, side1, side2, meta=None):
        try:
            v1 = self._validate_side_detail(side1, "蓝方")
            v2 = self._validate_side_detail(side2, "红方")
            if not (v1["valid"] and v2["valid"]):
                return {"error": "对战前校验未通过，禁止开战；请查看不合法精灵清单", "validation": safe_json({
                    "ok": False, "sides": {"side1": v1, "side2": v2},
                })}
            n1, e1 = self._prepare_side(side1, for_battle=False)
            n2, e2 = self._prepare_side(side2, for_battle=False)
            if e1 or e2:
                return {"error": "；".join(e1 + e2)}
            meta = dict(meta or {})
            if self.bp:
                self.bp.close()
            mode = meta.get("mode", "human")
            sub = meta.get("sub", "auto")
            if mode == "human":
                controllers = ["human", "ai"]
            elif sub == "sandbox":
                controllers = ["manual", "manual"]
            else:
                controllers = ["ai", "ai"]
            bp_sessions = {}
            bp_meta = dict(meta)
            bp_meta.setdefault("id", f"bp{int(time.time() * 1000)}")
            self._bp_meta = bp_meta
            for player, strat in ((0, meta.get("strat1", "normal")), (1, meta.get("strat2", "normal"))):
                if controllers[player] != "ai" or strat not in WEIGHT_STRATEGIES:
                    continue
                sess = None
                try:
                    sess = _make_ai_session(strat, player, bp_meta, bp_meta["id"])
                    sess.start_async()
                    bp_sessions[player] = sess
                except Exception as exc:
                    if sess is not None:
                        try:
                            sess.close()
                        except Exception:
                            pass
                    print(f"[bp] {strat} 模型初始化失败，将回退启发式 BP：{exc}", file=sys.stderr)
            self.bp = BpSession(
                self.rules, n1, n2,
                mode=mode, sub=sub,
                strat1=meta.get("strat1", "normal"), strat2=meta.get("strat2", "normal"),
                seed=meta.get("seed"), sessions=bp_sessions,
            )
            return safe_json({"ok": True, "bp": self.bp.state()})
        except Exception as e:
            traceback.print_exc()
            return {"error": f"BP 启动失败：{e}"}

    def bp_ban(self, side, slot):
        try:
            if not self.bp:
                return {"error": "当前没有进行中的 BP"}
            return safe_json(self.bp.act(int(side), "ban", int(slot)))
        except Exception as e:
            return {"error": f"BP 禁用失败：{e}"}

    def bp_pick(self, side, slot):
        try:
            if not self.bp:
                return {"error": "当前没有进行中的 BP"}
            return safe_json(self.bp.act(int(side), "pick", int(slot)))
        except Exception as e:
            return {"error": f"BP 选择失败：{e}"}

    def bp_adjust(self, side, action, slot):
        try:
            if not self.bp:
                return {"error": "当前没有进行中的 BP"}
            return safe_json(self.bp.adjust(int(side), str(action), int(slot)))
        except Exception as e:
            return {"error": f"BP 手动调整失败：{e}"}

    def _bp_ensure_session(self, side):
        """Lazily attach a weight BP model for manual sides using AI assistance."""
        bp = self.bp
        if bp is None or side in (None, -1) or side in bp.sessions:
            return
        side = int(side)
        strat = bp.strats[side]
        if strat not in WEIGHT_STRATEGIES or side in bp._model_failed:
            return
        meta = self._bp_meta or {"id": f"bp{int(time.time() * 1000)}"}
        sess = None
        try:
            sess = _make_ai_session(strat, side, meta, meta["id"])
            sess.start_async()
            bp.sessions[side] = sess
        except Exception as exc:
            if sess is not None:
                try:
                    sess.close()
                except Exception:
                    pass
            bp._model_failed.add(side)
            bp.log.append(f"{bp._label(side)} BP 模型不可用，已回退启发式：{exc}")

    def bp_auto_step(self, side=None):
        try:
            if not self.bp:
                return {"error": "当前没有进行中的 BP"}
            target = self.bp.turn_side if side is None else int(side)
            self._bp_ensure_session(target)
            return safe_json(self.bp.auto_step(side))
        except Exception as e:
            return {"error": f"AI 代决策失败：{e}"}

    def bp_state(self):
        if not self.bp:
            return {"error": "当前没有进行中的 BP"}
        return safe_json(self.bp.state())

    def bp_finish(self):
        try:
            if not self.bp or self.bp.phase != "done":
                return {"error": "BP 尚未完成"}
            st = self.bp.state()
            err = self.bp.validate_complete()
            if err:
                return {"error": err}
            fs = st["final_slots"]
            s1 = dict(self.bp.sides[0])
            s2 = dict(self.bp.sides[1])
            s1["pets"] = [s1["pets"][i] for i in fs["side1"]]
            s2["pets"] = [s2["pets"][i] for i in fs["side2"]]
            payload = {"ok": True, "side1": s1, "side2": s2, "bp_record": st["bp_record"]}
            self.bp.close()
            self._bp_meta = {}
            return safe_json(payload)
        except Exception as e:
            return {"error": f"BP 结果生成失败：{e}"}

    def bp_reset(self):
        if self.bp:
            self.bp.close()
        self.bp = None
        self._bp_meta = {}
        return {"ok": True}

    def _limit_battle_side(self, side, label, warnings):
        """本地引擎一队最多 6 只；12 槽阵容保留，开战时明确提示并取前 6 只。"""
        if len(side["pets"]) > ENGINE_PARTY_LIMIT:
            warnings.append(
                f"{label} 共 {len(side['pets'])} 只：本地引擎单场最多 {ENGINE_PARTY_LIMIT} 只上场，"
                f"已取前 {ENGINE_PARTY_LIMIT} 只进入本局（其余仍保留在 12 槽阵容中）"
            )
            side = dict(side)
            side["pets"] = side["pets"][:ENGINE_PARTY_LIMIT]
        return side

    def _apply_result_warnings(self, warnings, meta):
        if warnings:
            meta["warnings"] = list(warnings)
            if meta.get("lineup_note"):
                meta["lineup_note"] = "；".join(warnings)
            else:
                meta["lineup_note"] = "；".join(warnings)
        return meta

    def _save_battle(self, record):
        meta = record.get("meta") or {}
        bid = meta.get("id") or f"b{int(time.time() * 1000)}"
        meta["id"] = bid
        record["meta"] = meta
        try:
            path = _battle_path(bid)
            if path is None:
                raise ValueError(f"非法的对局记录 ID：{bid}")
            BATTLES_DIR.mkdir(parents=True, exist_ok=True)
            path.write_text(json.dumps(record, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
        except Exception:
            traceback.print_exc()
        return record

    def run_ai_battle(self, side1, side2, strat1="normal", strat2="normal", meta=None):
        try:
            n1, e1 = self._prepare_side(side1)
            n2, e2 = self._prepare_side(side2)
            if e1 or e2:
                return {"error": "；".join(e1 + e2)}
            warnings = []
            b1 = self._limit_battle_side(n1, "蓝方", warnings)
            b2 = self._limit_battle_side(n2, "红方", warnings)
            battle = to_engine_battle(self.rules, b1, b2)
            meta = dict(meta or {})
            meta["id"] = meta.get("id") or f"b{int(time.time() * 1000)}"
            meta["created"] = time.strftime("%Y-%m-%d %H:%M:%S")
            meta.setdefault("mode", "ai")
            meta.setdefault("submode", "auto")
            meta["teams"] = {
                "side1": [{"id": c["pet_id"], "name": c.get("name") or ""} for c in n1["pets"]],
                "side2": [{"id": c["pet_id"], "name": c.get("name") or ""} for c in n2["pets"]],
            }
            meta["team_settings"] = {
                "side1": {"title_id": n1["title_id"], "suit_id": n1["suit_id"]},
                "side2": {"title_id": n2["title_id"], "suit_id": n2["suit_id"]},
            }
            self._apply_result_warnings(warnings, meta)
            actions = []
            advisors = {}
            for _player, _strat in ((0, strat1), (1, strat2)):
                if len(battle["side1" if _player == 0 else "side2"]) != 6:
                    continue
                _sess = _make_ai_session(_strat, _player, meta, meta["id"])
                if _sess is not None:
                    advisors[_player] = _sess
            try:
                for _sess in advisors.values():
                    _sess.start_async()
                for _player, _sess in advisors.items():
                    try:
                        _sess.ensure_ready()
                    except DeepSeeError as exc:
                        _side = "蓝方" if _player == 0 else "红方"
                        _label = "伊优" if MODEL_FOR_STRATEGY.get(strat1 if _player == 0 else strat2) == "yiyou" else "巴鲁斯"
                        return {"error": f"{_side}策略模型（{_label}）加载失败：{exc}"}
                port = free_port()
                srv = SimServerProcess(ENGINE_EXE, ENGINE_DIR, port=port)
                with srv:
                    client = srv.connect()
                    client.sock.settimeout(30)
                    client.hello()

                    def choose(doc):
                        player = int(doc.get("player", 0))
                        strat = strat1 if player == 0 else strat2
                        sess = advisors.get(player)
                        act = None
                        if sess is not None:
                            try:
                                act = sess.choose(doc)
                            except Exception as exc:
                                traceback.print_exc()
                                warn = f"{'蓝方' if player == 0 else '红方'}策略模型出错，已回退启发式：{exc}"
                                if warn not in warnings:
                                    warnings.append(warn)
                        if act is None:
                            act = choose_ai_action(
                                doc, strat if strat not in WEIGHT_STRATEGIES else "hard", self.rules
                            )
                        actions.append({
                            "round": doc.get("round", 0), "player": player,
                            "cmd": act[0], "type": act[1], "index": act[2],
                            "label": action_label(act, doc, self.rules),
                        })
                        return act

                    result = client.run_battle(
                        battle["side1"], battle["side2"], equip=battle["equip"],
                        choose_action=choose, pvp=True,
                    )
                    client.close()
                self._apply_result_warnings(warnings, meta)
            finally:
                for _sess in advisors.values():
                    try:
                        _sess.close()
                    except Exception:
                        pass
            meta["winner"] = result.get("winner")
            meta["reason"] = result.get("reason")
            meta["round"] = (result.get("final") or {}).get("round", 0)
            meta["strategies"] = {"side1": strat1, "side2": strat2}
            record = {
                "meta": meta, "tape": result.get("tape") or [],
                "snapshots": result.get("snapshots") or [],
                "final": result.get("final"), "actions": actions,
            }
            record = self._save_battle(record)
            return safe_json({"ok": True, "record": record, "warnings": warnings})
        except Exception as e:
            traceback.print_exc()
            return {"error": f"引擎执行失败：{e}"}

    def manual_start(self, side1, side2, mode="human", strat1="normal", strat2="normal", meta=None):
        try:
            if self.manual:
                self.manual.close()
                self.manual = None
            n1, e1 = self._prepare_side(side1)
            n2, e2 = self._prepare_side(side2)
            if e1 or e2:
                return {"error": "；".join(e1 + e2)}
            warnings = []
            b1 = self._limit_battle_side(n1, "蓝方", warnings)
            b2 = self._limit_battle_side(n2, "红方", warnings)
            battle = to_engine_battle(self.rules, b1, b2)
            # 人机对战：红方是 AI，不提供药剂；蓝方和手动沙盘双方提供默认库存。
            if mode == "human":
                battle["medicines"] = {
                    "side1": battle["medicines"]["side1"],
                    "side2": {},
                }
            meta = dict(meta or {})
            meta["id"] = meta.get("id") or f"b{int(time.time() * 1000)}"
            meta["created"] = time.strftime("%Y-%m-%d %H:%M:%S")
            meta["mode"] = mode
            meta["submode"] = "human" if mode == "human" else "sandbox"
            meta["teams"] = {
                "side1": [{"id": c["pet_id"], "name": c.get("name") or ""} for c in n1["pets"]],
                "side2": [{"id": c["pet_id"], "name": c.get("name") or ""} for c in n2["pets"]],
            }
            meta["team_settings"] = {
                "side1": {"title_id": n1["title_id"], "suit_id": n1["suit_id"]},
                "side2": {"title_id": n2["title_id"], "suit_id": n2["suit_id"]},
            }
            self._apply_result_warnings(warnings, meta)
            meta["strategies"] = {"side1": strat1, "side2": strat2}
            if mode == "human":
                auto_players = {1}
            else:
                auto_players = set()
            sess = ManualSession(self, battle, auto_players, {0: strat1, 1: strat2}, meta)
            sess.start()
            self.manual = sess
            out = sess.advance()
            return safe_json({"ok": True, **out, "warnings": warnings})
        except Exception as e:
            traceback.print_exc()
            if self.manual:
                self.manual.close()
                self.manual = None
            if isinstance(e, TimeoutError) or "timed out" in str(e).lower():
                return {"error": "引擎启动超时：某只精灵的技能或配置未被 C++ 引擎接受，已停止开局；请更换该精灵或检查其技能配置"}
            return {"error": f"启动手动对局失败：{e}"}

    def manual_action(self, cmd, at, idx):
        if not self.manual:
            return {"error": "没有进行中的手动对局"}
        try:
            out = self.manual.act(cmd, at, idx)
            if out.get("done"):
                self.manual = None
            return safe_json({"ok": "error" not in out, **out})
        except Exception as e:
            traceback.print_exc()
            try:
                self.manual.close()
            except Exception:
                pass
            self.manual = None
            return {"error": f"引擎结算失败：{e}"}

    def manual_ai_step(self):
        if not self.manual:
            return {"error": "没有进行中的手动对局"}
        try:
            out = self.manual.ai_step()
            if out.get("done"):
                self.manual = None
            return safe_json({"ok": "error" not in out, **out})
        except Exception as e:
            traceback.print_exc()
            try:
                self.manual.close()
            except Exception:
                pass
            self.manual = None
            return {"error": f"AI 代打失败：{e}"}

    def manual_stop(self):
        if self.manual:
            self.manual.close()
            self.manual = None
        return {"ok": True}

    # ---------------- battles history ----------------
    def list_battles(self):
        out = []
        if BATTLES_DIR.exists():
            for p in sorted(BATTLES_DIR.glob("*.json"), key=lambda x: x.stat().st_mtime, reverse=True):
                try:
                    d = json.loads(p.read_text(encoding="utf-8"))
                    m = d.get("meta") or {}
                    out.append({
                        "id": m.get("id") or p.stem, "created": m.get("created", ""),
                        "mode": m.get("mode", ""), "submode": m.get("submode", ""),
                        "winner": m.get("winner"), "reason": m.get("reason", ""),
                        "round": m.get("round", 0), "teams": m.get("teams") or {},
                        "strategies": m.get("strategies") or {},
                        "frames": len(d.get("tape") or []),
                    })
                except Exception:
                    continue
        return safe_json(out)

    def get_battle(self, bid):
        p = _battle_path(bid)
        if p is None:
            return {"error": "对局记录 ID 非法"}
        if not p.exists():
            return {"error": "对局记录不存在"}
        try:
            return safe_json({"ok": True, "record": json.loads(p.read_text(encoding="utf-8"))})
        except Exception as e:
            return {"error": str(e)}

    def delete_battle(self, bid):
        p = _battle_path(bid)
        if p is None:
            return {"error": "对局记录 ID 非法"}
        if not p.exists():
            return {"error": "对局记录不存在"}
        try:
            p.unlink()
        except Exception as e:
            return {"error": f"删除失败：{e}"}
        return {"ok": True}


def main():
    import webview

    index = UI_DIR / "index.html"
    api = Api()
    window = webview.create_window(
        "ComboSeer · 赛尔模拟对战与复盘", url=str(index),
        js_api=api, width=1500, height=940, min_size=(1180, 760),
        background_color="#111418", text_select=True,
    )
    webview.start(debug=False, private_mode=False)


if __name__ == "__main__":
    main()
