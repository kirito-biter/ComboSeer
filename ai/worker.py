"""Standalone DeepSee-R policy worker for ComboSeer.

Run with a DeepSee bundled Python runtime:
    runtime\\python.exe deepsee_worker.py <package-root>

Protocol: one JSON object per line on stdin / stdout.
"""
from __future__ import annotations

import json
import os
import sys
import traceback
from pathlib import Path


def _send(out, payload):
    out.write(json.dumps(payload, ensure_ascii=False) + "\n")
    out.flush()


def _bp_slim(items):
    out = []
    for item in items or []:
        if not isinstance(item, dict):
            continue
        try:
            catch_time = int(item.get("catch_time"))
            pet_id = int(item.get("pet_id"))
        except Exception:
            continue
        row = {
            "action_type": item.get("action_type"),
            "pet_id": pet_id,
            "catch_time": catch_time,
            "label": item.get("label") or "",
        }
        if item.get("confidence") is not None:
            try:
                row["confidence"] = float(item.get("confidence"))
            except Exception:
                pass
        out.append(row)
    return out


def _bp_sanitize_bag(rt, bag):
    """Keep only pets the BP model scored and that satisfy its PvP quota."""
    rules = getattr(getattr(rt, "pool", None), "rules", None)
    groups = getattr(rules, "groups", {}) if rules is not None else {}
    out = []
    counts = {}
    seen = set()
    for p in bag or []:
        try:
            pid = int(p.get("pet_id"))
        except Exception:
            continue
        if pid not in rt.index or pid in seen:
            continue
        meta = groups.get(pid) if hasattr(groups, "get") else None
        if meta is not None:
            try:
                group_id, cap = meta
                cap = int(cap)
            except Exception:
                group_id, cap = None, None
            if cap is not None:
                if cap <= 0 or counts.get(group_id, 0) >= cap:
                    continue
                counts[group_id] = counts.get(group_id, 0) + 1
        try:
            catch_time = int(p.get("catch_time"))
            slot = int(p.get("slot", len(out)))
        except Exception:
            continue
        out.append({"slot": slot, "catch_time": catch_time, "pet_id": pid})
        seen.add(pid)
    return out


def main():
    real_out = sys.stdout
    sys.stdout = sys.stderr  # keep model/library prints away from the protocol stream
    try:
        sys.stdin.reconfigure(encoding="utf-8")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
        real_out.reconfigure(encoding="utf-8")
    except Exception:
        pass

    if len(sys.argv) < 2:
        _send(real_out, {"ok": False, "error": "missing package root"})
        return 1
    pkg = Path(sys.argv[1]).resolve()
    active_file = pkg / "active"
    if not active_file.is_file():
        _send(real_out, {"ok": False, "error": f"缺少 active 文件：{pkg}"})
        return 1
    root = pkg / active_file.read_text(encoding="utf-8-sig").strip()
    if not root.is_dir():
        _send(real_out, {"ok": False, "error": f"模型发布目录不存在：{root}"})
        return 1

    os.environ.update(
        SEER_ENGINE=str(root / "engine"),
        SEER_CPU="1",
        THREADS="1",
        OPENBLAS_NUM_THREADS="1",
        OMP_NUM_THREADS="1",
        MKL_NUM_THREADS="1",
    )
    sys.path[:0] = [str(pkg / "engine"), str(root / "see")]
    os.chdir(root / "engine")

    try:
        import policy  # noqa: WC  (package-local module)
    except Exception as exc:
        traceback.print_exc()
        _send(real_out, {"ok": False, "error": f"加载策略代码失败：{exc}"})
        return 1

    runtime_dir = pkg / "runtime"
    if not runtime_dir.is_dir():
        runtime_dir = pkg.parent / "runtime"
    try:
        dll_dirs = [os.add_dll_directory(str(root / "build"))]
        if runtime_dir.is_dir():
            dll_dirs.append(os.add_dll_directory(str(runtime_dir)))
        rt = policy.Runtime()
    except Exception as exc:
        traceback.print_exc()
        _send(real_out, {"ok": False, "error": f"模型或引擎加载失败：{exc}"})
        return 1

    _send(real_out, {"ok": True, "ready": True, "model": rt.version.get("release", "")})

    for raw in sys.stdin:
        if not raw.strip():
            continue
        try:
            req = json.loads(raw)
            cmd = req.get("cmd")
            if cmd == "open":
                rt.open(req["battle"])
                _send(real_out, {"ok": True})
            elif cmd == "decide":
                state = req["state"]
                legal = req.get("legal") or []
                round_no = req.get("round")
                rt.sync(state, live=True, round_no=round_no)
                res = rt.decide(state, {"legal_actions": legal}, None)
                top = res.get("top") or []
                _send(real_out, {
                    "ok": True,
                    "top": top[:3],
                    "win_prob": res.get("win_prob"),
                    "model_ms": res.get("model_ms"),
                })
            elif cmd == "bp":
                bp = dict(req.get("bp") or {})
                my_bag = _bp_sanitize_bag(rt, bp.get("my_bag"))
                opponent_pool = _bp_sanitize_bag(rt, bp.get("opponent_pool"))
                if len(my_bag) < 6 or len(opponent_pool) < 6:
                    _send(real_out, {"ok": False, "error": "BP 可用候选不足 6 只（模型未学习或竞技限制）"})
                    continue
                bp["my_bag"] = my_bag
                bp["opponent_pool"] = opponent_pool
                bp["rule_mode"] = bp.get("rule_mode") or "sports"
                bp["partial"] = False
                result, _board, _turn = rt.bp(bp)
                _send(real_out, {
                    "ok": True,
                    "top": _bp_slim(result.get("top")),
                    "selection": _bp_slim(result.get("selection")),
                    "win_prob": float(result.get("win_prob")) if result.get("win_prob") is not None else None,
                    "model_ms": result.get("model_ms"),
                    "notice": result.get("notice"),
                })
            elif cmd == "quit":
                _send(real_out, {"ok": True})
                break
            else:
                _send(real_out, {"ok": False, "error": f"unknown command: {cmd}"})
        except Exception as exc:
            traceback.print_exc()
            _send(real_out, {"ok": False, "error": str(exc) or exc.__class__.__name__})
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except SystemExit:
        raise
    except Exception as exc:
        traceback.print_exc()
        try:
            sys.__stdout__.write(json.dumps({"ok": False, "error": str(exc)}, ensure_ascii=False) + "\n")
            sys.__stdout__.flush()
        except Exception:
            pass
        raise SystemExit(1)
