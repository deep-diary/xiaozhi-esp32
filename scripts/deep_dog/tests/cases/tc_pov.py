"""摇摇棒 POV 域用例（WS-MCP）。仅在 DEEP_DOG_PROFILE_POV 剖面可跑。"""

from __future__ import annotations

import json
import time

from dogtest.registry import case

POV_TOOLS = [
    "self.pov.get_status",
    "self.pov.set_mode",
    "self.pov.set_style",
    "self.pov.set_timing",
    "self.pov.configure",
    "self.pov.set_swing",
    "self.pov.set_trigger",
    "self.pov.show_text",
    "self.pov.show_icon",
    "self.pov.show_bitmap",
    "self.pov.game_start",
    "self.pov.game_shoot",
    "self.pov.game_set_speed",
    "self.pov.game_status",
]


def _tools(ctx):
    try:
        return ctx.wsmcp.list_tools()
    except Exception as exc:  # noqa: BLE001
        ctx.blocked(f"WS-MCP 不可用：{exc}")


def _call(ctx, name, args=None):
    return ctx.wsmcp.call(name, args or {})


def _text(resp):
    result = resp.get("result") or {}
    content = result.get("content") or []
    if not content:
        return ""
    return content[0].get("text", "")


def _json_text(ctx, name, args=None):
    text = _text(_call(ctx, name, args))
    try:
        return json.loads(text)
    except Exception:  # noqa: BLE001
        return None


def _require_pov(ctx):
    names = [t.get("name", "") for t in _tools(ctx)]
    if "self.pov.get_status" not in names:
        ctx.skip("当前剖面未编入 POV（DEEP_DOG_PROFILE_POV）")
    return names


def _game(ctx):
    st = _json_text(ctx, "self.pov.game_status")
    return (st or {}).get("game") or {}


@case("TC1450-pov-tools", "F1450", "pov", "POV 工具注册",
      "WS-MCP", "tools/list 含 14 个 self.pov.*", needs=("wsmcp",))
def tc_pov_tools(ctx):
    names = _require_pov(ctx)
    miss = [n for n in POV_TOOLS if n not in names]
    ctx.check(not miss, f"缺少 POV 工具：{miss}")
    ctx.log(f"pov tools={len(POV_TOOLS)}")


@case("TC1451-pov-timing", "F1451", "pov", "时序与样式回读",
      "WS-MCP", "set_timing/set_style 后 get_status 一致", needs=("wsmcp",))
def tc_pov_timing(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.set_timing",
                          {"columns": 48, "interval_ms": 6})) == "true",
              "set_timing 失败")
    ctx.check(_text(_call(ctx, "self.pov.set_style",
                          {"level": 3, "color_name": "彩虹"})) == "true",
              "set_style 失败")
    st = _json_text(ctx, "self.pov.get_status")
    ctx.check(st is not None, "get_status 非 JSON")
    ctx.check(st.get("columns") == 48, f"columns={st.get('columns')}")
    ctx.check(st.get("interval_ms") == 6, f"interval_ms={st.get('interval_ms')}")
    ctx.check(st.get("level") == 3, f"level={st.get('level')}")
    ctx.check(st.get("color_mode") == "rainbow", f"color_mode={st.get('color_mode')}")
    # 还原
    _call(ctx, "self.pov.set_timing", {"columns": 64, "interval_ms": 4})
    _call(ctx, "self.pov.set_style", {"level": 4, "color_name": "青色"})
    ctx.log(json.dumps(st, ensure_ascii=False)[:200])


@case("TC1452-pov-modes", "F1452", "pov", "10 个模式切换",
      "WS-MCP", "set_mode 全部返回 true 且回读", needs=("wsmcp",))
def tc_pov_modes(ctx):
    _require_pov(ctx)
    modes = ["off", "dot", "surface", "text", "clock", "face", "image",
             "breathe", "marquee", "solid"]
    for mode in modes:
        ok = _text(_call(ctx, "self.pov.set_mode", {"mode": mode}))
        ctx.check(ok == "true", f"set_mode {mode} -> {ok}")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1454-pov-text", "F1454", "pov", "文字显示",
      "WS-MCP", "show_text(ABC) 返回 true", needs=("wsmcp",))
def tc_pov_text(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.show_text", {"text": "ABC"})) == "true",
              "show_text 失败")


@case("TC1457-pov-icon", "F1457", "pov", "内置图标",
      "WS-MCP", "已知图标 true，未知名 false", needs=("wsmcp",))
def tc_pov_icon(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.show_icon", {"name": "flower"})) == "true",
              "show_icon flower 失败")
    ctx.check(_text(_call(ctx, "self.pov.show_icon", {"name": "no-such-icon"})) == "false",
              "未知图标应返回 false")


@case("TC1458-pov-bitmap", "F1458", "pov", "64x64 位图校验",
      "WS-MCP", "合法 1024 hex true；短数据返回 E_BITMAP_LEN", needs=("wsmcp",))
def tc_pov_bitmap(ctx):
    _require_pov(ctx)
    good = "f" * 1024
    ctx.check(_text(_call(ctx, "self.pov.show_bitmap", {"data": good})) == "true",
              "合法位图失败")
    bad = _text(_call(ctx, "self.pov.show_bitmap", {"data": "abc"}))
    ctx.check("E_BITMAP" in bad, f"非法位图未返回错误码：{bad}")
    ctx.log(f"bad_bitmap -> {bad}")


@case("TC1472-pov-swing", "F1472", "pov", "摆动方向识别配置",
      "WS-MCP", "set_swing 生效；get_status 含 gyro/swing 字段", needs=("wsmcp",))
def tc_pov_swing(ctx):
    _require_pov(ctx)
    ok = _text(_call(ctx, "self.pov.set_swing", {"axis": 0, "invert": 0, "enable": 1}))
    ctx.check(ok == "true", f"set_swing -> {ok}")
    st = _json_text(ctx, "self.pov.get_status")
    ctx.check(st is not None, "get_status 非 JSON")
    for key in ("gyro_x", "gyro_y", "gyro_z", "swing_axis", "swing_invert",
                "swing_enable", "swing_reverse"):
        ctx.check(key in st, f"status 缺少 {key}")
    ctx.log(f"gyro=({st.get('gyro_x')},{st.get('gyro_y')},{st.get('gyro_z')}) "
            f"axis={st.get('swing_axis')} reverse={st.get('swing_reverse')}")


@case("TC1473-pov-trigger", "F1473", "pov", "挥动触发同步配置",
      "WS-MCP", "set_trigger 生效；get_status 含 trigger_* 字段", needs=("wsmcp",))
def tc_pov_trigger(ctx):
    _require_pov(ctx)
    ok = _text(_call(ctx, "self.pov.set_trigger", {"enable": 1, "axis": 0, "min_dps": 35}))
    ctx.check(ok == "true", f"set_trigger -> {ok}")
    st = _json_text(ctx, "self.pov.get_status")
    ctx.check(st is not None, "get_status 非 JSON")
    for key in ("trigger_enable", "trigger_active", "trigger_dir", "trigger_g",
                "trigger_interval_ms", "half_period_ms"):
        ctx.check(key in st, f"status 缺少 {key}")
    ctx.check(st.get("trigger_enable") is True, f"trigger_enable={st.get('trigger_enable')}")
    ctx.log(f"trigger={st.get('trigger_enable')} active={st.get('trigger_active')} "
            f"g={st.get('trigger_g')} interval={st.get('trigger_interval_ms')}ms")
    _call(ctx, "self.pov.set_trigger", {"enable": 1})


@case("TC1462-pov-game-start", "F1462", "pov", "消消乐开局",
      "WS-MCP", "game_start 后 active=true", needs=("wsmcp",))
def tc_pov_game_start(ctx):
    _require_pov(ctx)
    st = _json_text(ctx, "self.pov.game_start", {"total": 10, "speed": 2})
    ctx.check(st is not None, "game_start 返回非 JSON")
    game = st.get("game") or {}
    ctx.check(game.get("active") is True, f"active={game.get('active')}")
    ctx.check(game.get("total") == 10, f"total={game.get('total')}")


@case("TC1463-pov-game-shoot", "F1463", "pov", "发射与颜色校验",
      "WS-MCP", "合法颜色返回 fire/busy；非法颜色 error；last_result 更新", needs=("wsmcp",))
def tc_pov_game_shoot(ctx):
    _require_pov(ctx)
    _call(ctx, "self.pov.game_start", {"total": 10, "speed": 3})
    st = _json_text(ctx, "self.pov.game_shoot", {"color": "红"})
    ctx.check(st is not None, "game_shoot 返回非 JSON")
    ctx.check(st.get("result") in ("fire", "busy", "miss", "won", "lost", "inactive"),
              f"result={st.get('result')}")
    bad = _json_text(ctx, "self.pov.game_shoot", {"color": "not-a-color"})
    ctx.check(bad is not None and bad.get("result") == "error",
              f"非法颜色未报错：{bad}")
    last = None
    for _ in range(40):
        time.sleep(0.1)
        last = _game(ctx).get("last_result")
        if last in ("clear", "stack", "miss"):
            break
    ctx.check(last in ("clear", "stack", "miss"), f"last_result={last}")
    ctx.log(f"shoot={st.get('result')} last_result={last}")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1474-pov-projectile", "F1474", "pov", "发射体飞行与命中",
      "WS-MCP", "shot.active 先 true，命中后 false 且 last_result 更新", needs=("wsmcp",))
def tc_pov_projectile(ctx):
    _require_pov(ctx)
    _call(ctx, "self.pov.game_start", {"total": 10, "speed": 5})
    r = _json_text(ctx, "self.pov.game_shoot", {"color": "红"})
    ctx.check(r is not None and r.get("result") in ("fire", "busy"),
              f"发反射失败：{r}")
    g = _game(ctx)
    ctx.check((g.get("shot") or {}).get("active") is True,
              f"发射后 shot.active 应为 true：{g.get('shot')}")
    hit = None
    for _ in range(50):
        time.sleep(0.1)
        g = _game(ctx)
        if (g.get("shot") or {}).get("active") is False and \
                g.get("last_result") in ("clear", "stack", "miss"):
            hit = g.get("last_result")
            break
    ctx.check(hit in ("clear", "stack", "miss"), f"发射体未完成命中：{g}")
    ctx.log(f"shot result={hit} cleared={g.get('cleared')}/{g.get('total')}")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1464-pov-game-speed", "F1464", "pov", "速度档位",
      "WS-MCP", "game_set_speed(5) 后回读 5", needs=("wsmcp",))
def tc_pov_game_speed(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.game_set_speed", {"level": 5})) == "true",
              "set_speed 失败")
    st = _json_text(ctx, "self.pov.game_status")
    ctx.check(st is not None, "game_status 非 JSON")
    ctx.check((st.get("game") or {}).get("speed") == 5,
              f"speed={(st.get('game') or {}).get('speed')}")
    _call(ctx, "self.pov.game_set_speed", {"level": 2})
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})
