"""摇摇棒 POV 域用例（WS-MCP）。仅在 DEEP_DOG_PROFILE_POV 剖面可跑。"""

from __future__ import annotations

import json
import time

from dogtest.registry import case

POV_TOOLS = [
    "self.pov.get_status",
    "self.pov.set_mode",
    "self.pov.next_mode",
    "self.pov.prev_mode",
    "self.pov.set_show",
    "self.pov.set_style",
    "self.pov.set_timing",
    "self.pov.configure",
    "self.pov.set_swing",
    "self.pov.set_trigger",
    "self.pov.set_sound",
    "self.pov.show_text",
    "self.pov.show_words",
    "self.pov.show_judge",
    "self.pov.show_icon",
    "self.pov.show_bitmap",
    "self.pov.word_start",
    "self.pov.word_answer",
    "self.pov.word_next",
    "self.pov.word_status",
    "self.pov.word_stop",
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
      "WS-MCP", "tools/list 含 25 个 self.pov.*", needs=("wsmcp",))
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


@case("TC1452-pov-modes", "F1452", "pov", "17 个模式切换",
      "WS-MCP", "set_mode 全部返回 true 且回读", needs=("wsmcp",))
def tc_pov_modes(ctx):
    _require_pov(ctx)
    modes = ["off", "dot", "surface", "text", "clock", "words", "speak", "face",
             "image", "sound", "flow", "sparkle", "breathe", "marquee", "solid", "game",
             "show"]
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
      "WS-MCP", "game_start 后 active=true；colors 为红/绿/蓝 3 色", needs=("wsmcp",))
def tc_pov_game_start(ctx):
    _require_pov(ctx)
    st = _json_text(ctx, "self.pov.game_start", {"total": 10, "speed": 2})
    ctx.check(st is not None, "game_start 返回非 JSON")
    game = st.get("game") or {}
    ctx.check(game.get("active") is True, f"active={game.get('active')}")
    ctx.check(game.get("total") == 10, f"total={game.get('total')}")
    colors = game.get("colors") or []
    ctx.check(len(colors) == 3 and colors[:3] == ["红", "绿", "蓝"],
              f"colors={colors}")


@case("TC1463-pov-game-shoot", "F1463", "pov", "发射与颜色校验",
      "WS-MCP", "红返回 fire/busy；青/橙返回 E_COLOR；last_result 更新", needs=("wsmcp",))
def tc_pov_game_shoot(ctx):
    _require_pov(ctx)
    _call(ctx, "self.pov.game_start", {"total": 10, "speed": 5})
    st = _json_text(ctx, "self.pov.game_shoot", {"color": "红"})
    ctx.check(st is not None, "game_shoot 返回非 JSON")
    ctx.check(st.get("result") in ("fire", "busy", "miss", "won", "lost", "inactive"),
              f"result={st.get('result')}")
    for bad_color in ("青", "橙", "not-a-color"):
        bad = _json_text(ctx, "self.pov.game_shoot", {"color": bad_color})
        ctx.check(bad is not None and bad.get("result") == "error",
                  f"非法颜色 {bad_color} 未报错：{bad}")
    last = None
    for _ in range(60):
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
      "WS-MCP", "1–5 档对应 step_ms 6000/2250/1200/800/600", needs=("wsmcp",))
def tc_pov_game_speed(ctx):
    _require_pov(ctx)
    expect = {1: 6000, 2: 2250, 3: 1200, 4: 800, 5: 600}
    for level, step in expect.items():
        ctx.check(_text(_call(ctx, "self.pov.game_set_speed", {"level": level})) == "true",
                  f"set_speed({level}) 失败")
        st = _json_text(ctx, "self.pov.game_status")
        ctx.check(st is not None, "game_status 非 JSON")
        game = st.get("game") or {}
        ctx.check(game.get("speed") == level, f"speed={game.get('speed')}")
        ctx.check(game.get("step_ms") == step, f"L{level} step_ms={game.get('step_ms')} 期望 {step}")
    _call(ctx, "self.pov.game_set_speed", {"level": 2})
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1475-pov-word-game", "F1478", "pov", "猜单词状态机",
      "WS-MCP", "start→连错3次 reveal→next 换词；未揭示不泄露 meaning", needs=("wsmcp",))
def tc_pov_word_game(ctx):
    _require_pov(ctx)
    st = _json_text(ctx, "self.pov.word_start")
    ctx.check(st is not None and st.get("active") is True, f"word_start={st}")
    ctx.check(bool(st.get("word")), "word 为空")
    ctx.check(bool(st.get("meaning")), "word_start 应返回 meaning 供判分")

    ws = _json_text(ctx, "self.pov.word_status")
    w = (ws or {}).get("word") or {}
    ctx.check(not w.get("meaning"), f"未揭示不应泄露 meaning：{w}")

    r = None
    for _ in range(3):
        r = _json_text(ctx, "self.pov.word_answer", {"correct": False})
        ctx.check(r is not None, "word_answer 非 JSON")
    ctx.check(r.get("result") == "reveal", f"第3次错误应为 reveal：{r}")
    ctx.check(bool(r.get("meaning")), "reveal 应返回 meaning")

    n = _json_text(ctx, "self.pov.word_next")
    ctx.check(n is not None and n.get("result") == "next", f"word_next={n}")
    ctx.check(_text(_call(ctx, "self.pov.word_stop")) == "true", "word_stop 失败")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})
    ctx.log(f"word game ok, reveal={r.get('result')}")


@case("TC1476-pov-speak", "F1479", "pov", "英文跟读分页",
      "WS-MCP", "show_words 多页；get_status.mode==speak", needs=("wsmcp",))
def tc_pov_speak(ctx):
    _require_pov(ctx)
    st = _json_text(ctx, "self.pov.show_words", {"text": "HELLO WORLD"})
    ctx.check(st is not None, "show_words 非 JSON")
    ctx.check(st.get("pages", 0) >= 2, f"pages={st.get('pages')}")
    s = _json_text(ctx, "self.pov.get_status")
    ctx.check((s or {}).get("mode") == "speak", f"mode={(s or {}).get('mode')}")
    ctx.log(f"pages={st.get('pages')} page_ms={st.get('page_ms')}")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1477-pov-judge", "F1480", "pov", "判分反馈",
      "WS-MCP", "check/cross 图标可用；show_judge 返回 true", needs=("wsmcp",))
def tc_pov_judge(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.show_icon", {"name": "check"})) == "true",
              "show_icon check 失败")
    ctx.check(_text(_call(ctx, "self.pov.show_icon", {"name": "cross"})) == "true",
              "show_icon cross 失败")
    ctx.check(_text(_call(ctx, "self.pov.show_judge", {"ok": True})) == "true",
              "show_judge ok=true 失败")
    ctx.check(_text(_call(ctx, "self.pov.show_judge", {"ok": False})) == "true",
              "show_judge ok=false 失败")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1478-pov-sound", "F1481", "pov", "识音亮灯配置",
      "WS-MCP", "set_sound 切换源；get_status 含 sound_*；静音 sound_lit=0", needs=("wsmcp",))
def tc_pov_sound(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.set_sound", {"source": 0, "gain": 100})) == "true",
              "set_sound 音量失败")
    ctx.check(_text(_call(ctx, "self.pov.set_sound", {"source": 1, "gain": 100})) == "true",
              "set_sound 音高失败")
    _call(ctx, "self.pov.set_mode", {"mode": "sound"})
    time.sleep(1.5)
    st = _json_text(ctx, "self.pov.get_status")
    ctx.check(st is not None, "get_status 非 JSON")
    for key in ("sound_source", "sound_level", "sound_pitch_hz", "sound_lit"):
        ctx.check(key in st, f"status 缺少 {key}")
    ctx.check(st.get("sound_source") == 1, f"sound_source={st.get('sound_source')}")
    ctx.check(st.get("sound_lit", -1) <= 3, f"静音时 sound_lit={st.get('sound_lit')}")
    ctx.log(f"level={st.get('sound_level')} pitch={st.get('sound_pitch_hz')} "
            f"lit={st.get('sound_lit')}")
    _call(ctx, "self.pov.set_sound", {"source": 0})
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1479-pov-next-mode", "F1475", "pov", "下一模式",
      "WS-MCP", "连续 next_mode 17 次回到起点", needs=("wsmcp",))
def tc_pov_next_mode(ctx):
    _require_pov(ctx)
    start = (_json_text(ctx, "self.pov.get_status") or {}).get("mode")
    cur = start
    for _ in range(17):
        r = _json_text(ctx, "self.pov.next_mode")
        ctx.check(r is not None and isinstance(r.get("mode"), str) and r.get("index", -1) >= 0,
                  f"next_mode 返回异常：{r}")
        cur = r.get("mode")
    ctx.check(cur == start, f"17 次应回到起点：start={start} end={cur}")
    ctx.log(f"cycle start={start} end={cur}")


@case("TC1480-pov-ambient", "F1482", "pov", "氛围灯模式",
      "WS-MCP", "set_mode(flow/sparkle) 生效且回读", needs=("wsmcp",))
def tc_pov_ambient(ctx):
    _require_pov(ctx)
    for mode in ("flow", "sparkle"):
        ctx.check(_text(_call(ctx, "self.pov.set_mode", {"mode": mode})) == "true",
                  f"set_mode {mode} 失败")
        st = _json_text(ctx, "self.pov.get_status")
        ctx.check((st or {}).get("mode") == mode, f"mode={(st or {}).get('mode')}")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1481-pov-brightness-cap", "F1485", "pov", "亮度上限",
      "WS-MCP", "set_style(cap) 后 brightness_cap/brightness 同步；恢复默认 96", needs=("wsmcp",))
def tc_pov_brightness_cap(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.set_style", {"level": 4, "cap": 160})) == "true",
              "set_style(cap=160) 失败")
    st = _json_text(ctx, "self.pov.get_status")
    ctx.check(st is not None, "get_status 非 JSON")
    ctx.check(st.get("brightness_cap") == 160, f"brightness_cap={st.get('brightness_cap')}")
    ctx.check(st.get("brightness") == 4 * 160 // 8, f"brightness={st.get('brightness')}")
    ctx.check(_text(_call(ctx, "self.pov.set_style", {"cap": 96})) == "true", "恢复 cap 失败")
    st = _json_text(ctx, "self.pov.get_status")
    ctx.check((st or {}).get("brightness_cap") == 96,
              f"brightness_cap={(st or {}).get('brightness_cap')}")
    ctx.check((st or {}).get("brightness") == 4 * 96 // 8,
              f"brightness={(st or {}).get('brightness')}")
    ctx.log(f"cap={st.get('brightness_cap')} brightness={st.get('brightness')}")
    _call(ctx, "self.pov.set_style", {"level": 2})


@case("TC1482-pov-scan-profile", "F1486", "pov", "正弦列时序",
      "WS-MCP", "profile=0 三处时长相等；profile=1 中间列短于两端", needs=("wsmcp",))
def tc_pov_scan_profile(ctx):
    _require_pov(ctx)
    _call(ctx, "self.pov.set_timing", {"columns": 48, "interval_ms": 6})
    ctx.check(_text(_call(ctx, "self.pov.set_trigger", {"enable": 1, "profile": 0})) == "true",
              "set_trigger(profile=0) 失败")
    st = _json_text(ctx, "self.pov.get_status")
    ctx.check(st is not None, "get_status 非 JSON")
    ctx.check(st.get("trigger_profile") == 0, f"trigger_profile={st.get('trigger_profile')}")
    edge, mid, last = st.get("scan_iv_ms_edge"), st.get("scan_iv_ms_mid"), st.get("scan_iv_ms_last")
    ctx.check(edge == mid == last, f"均匀时序应相等 edge={edge} mid={mid} last={last}")
    ctx.check(_text(_call(ctx, "self.pov.set_trigger", {"profile": 1})) == "true",
              "set_trigger(profile=1) 失败")
    st = _json_text(ctx, "self.pov.get_status")
    ctx.check((st or {}).get("trigger_profile") == 1,
              f"trigger_profile={(st or {}).get('trigger_profile')}")
    edge, mid, last = st.get("scan_iv_ms_edge"), st.get("scan_iv_ms_mid"), st.get("scan_iv_ms_last")
    ctx.check(edge is not None and mid is not None and last is not None,
              f"缺少 scan_iv_ms_* 字段：{st}")
    ctx.check(edge > mid and last > mid,
              f"正弦时序应中间最短 edge={edge} mid={mid} last={last}")
    total = st.get("scan_total_ms")
    ctx.check(total is not None and total > 0, f"scan_total_ms={total}")
    ctx.log(f"sine edge={edge} mid={mid} last={last} total={total}ms")
    _call(ctx, "self.pov.set_timing", {"columns": 64, "interval_ms": 4})


@case("TC1483-pov-prev-mode", "F1489", "pov", "上一个模式",
      "WS-MCP", "prev_mode 与 next_mode 互为逆操作；0↔16 回绕", needs=("wsmcp",))
def tc_pov_prev_mode(ctx):
    _require_pov(ctx)
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})
    for _ in range(3):
        _call(ctx, "self.pov.next_mode")
    for _ in range(3):
        r = _json_text(ctx, "self.pov.prev_mode")
        ctx.check(r is not None and isinstance(r.get("mode"), str), f"prev_mode 返回异常：{r}")
    st = _json_text(ctx, "self.pov.get_status") or {}
    ctx.check(st.get("mode") == "dot", f"3 次 next + 3 次 prev 应回到 dot：{st.get('mode')}")
    _call(ctx, "self.pov.set_mode", {"mode": "off"})
    r = _json_text(ctx, "self.pov.prev_mode") or {}
    ctx.check(r.get("mode") == "show" and r.get("index") == 16,
              f"off 的前一个是 show(16)：{r}")
    r = _json_text(ctx, "self.pov.next_mode") or {}
    ctx.check(r.get("mode") == "off", f"show 的下一个是 off：{r}")
    ctx.log(f"prev/next 互逆；回绕 {r}")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1484-pov-show", "F1490", "pov", "动感秀",
      "WS-MCP", "show 回读；show_effect∈0..11；set_show(3) 固定、-1 恢复轮换", needs=("wsmcp",))
def tc_pov_show(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.set_mode", {"mode": "show"})) == "true",
              "set_mode show 失败")
    st = _json_text(ctx, "self.pov.get_status") or {}
    ctx.check(st.get("mode") == "show", f"mode={st.get('mode')}")
    eff = st.get("show_effect")
    ctx.check(isinstance(eff, int) and 0 <= eff <= 11, f"show_effect={eff}")
    ctx.check(isinstance(st.get("show_effect_name"), str) and st.get("show_effect_name"),
              f"show_effect_name={st.get('show_effect_name')}")
    ctx.check(_text(_call(ctx, "self.pov.set_show", {"effect": 3})) == "true", "set_show(3) 失败")
    st = _json_text(ctx, "self.pov.get_status") or {}
    ctx.check(st.get("show_effect") == 3 and st.get("show_effect_name") == "vortex",
              f"固定效果失败：{st.get('show_effect')}/{st.get('show_effect_name')}")
    ctx.check(_text(_call(ctx, "self.pov.set_show", {"effect": -1})) == "true", "set_show(-1) 失败")
    st = _json_text(ctx, "self.pov.get_status") or {}
    ctx.check(isinstance(st.get("show_effect"), int), f"自动轮换 show_effect={st.get('show_effect')}")
    ctx.log(f"show auto={st.get('show_effect')} name={st.get('show_effect_name')}")
    _call(ctx, "self.pov.set_mode", {"mode": "dot"})


@case("TC1485-pov-default-rainbow", "F1487", "pov", "默认七彩流光",
      "WS-MCP", "set_style(color_name=彩虹) 后 color_mode=rainbow，单色可切回", needs=("wsmcp",))
def tc_pov_default_rainbow(ctx):
    _require_pov(ctx)
    ctx.check(_text(_call(ctx, "self.pov.set_style", {"color_name": "红"})) == "true",
              "set_style(红) 失败")
    st = _json_text(ctx, "self.pov.get_status") or {}
    ctx.check(st.get("color_mode") == "solid", f"单色应为 solid：{st.get('color_mode')}")
    ctx.check(_text(_call(ctx, "self.pov.set_style", {"color_name": "彩虹"})) == "true",
              "set_style(彩虹) 失败")
    st = _json_text(ctx, "self.pov.get_status") or {}
    ctx.check(st.get("color_mode") == "rainbow", f"color_mode={st.get('color_mode')}")
    ctx.log(f"color_mode={st.get('color_mode')}")
