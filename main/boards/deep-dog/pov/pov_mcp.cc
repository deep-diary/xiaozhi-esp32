#include "config.h"
#include "pov/pov_mcp.h"

#if DEEP_DOG_POV_ENABLE

#include <esp_log.h>

#include <string>

#include "mcp_server.h"
#include "pov/pov_engine.h"

#define TAG "pov_mcp"

void RegisterPovMcpTools(McpServer& mcp_server, PovEngine* engine) {
    if (!engine || !engine->ok()) {
        ESP_LOGW(TAG, "skip MCP tools (no POV strip)");
        return;
    }

    mcp_server.AddTool(
        "self.pov.get_status",
        "获取摇摇棒当前状态（模式/颜色/亮度/列数/列间隔/翻转/游戏战况）。Get POV status.",
        PropertyList(),
        [engine](const PropertyList&) -> ReturnValue { return engine->StatusJson(); });

    mcp_server.AddTool(
        "self.pov.set_mode",
        "切换摇摇棒模式：off/dot(点成线)/surface(线成面)/text(数字字母)/clock(时钟)/"
        "words(猜单词)/speak(英文跟读)/face(表情)/image(画面)/sound(识音亮灯)/"
        "flow(双向流星)/sparkle(星光闪烁)/breathe(呼吸)/marquee(跑马)/solid(全亮)/game(消消乐)/"
        "show(动感秀)。",
        PropertyList({Property("mode", kPropertyTypeString)}),
        [engine](const PropertyList& props) -> ReturnValue {
            const std::string mode = props["mode"].value<std::string>();
            const bool ok = engine->SetMode(mode);
            ESP_LOGI(TAG, "set_mode %s ok=%d", mode.c_str(), ok ? 1 : 0);
            return ok;
        });

    mcp_server.AddTool(
        "self.pov.set_style",
        "设置摇摇棒颜色/亮度：r,g,b 0-255；level 0-8；cap 亮度上限 8-255（默认96，接锂电池可用语音调高，重启恢复）；"
        "color_name 可用 红/绿/蓝/青/黄/紫/橙/粉/白/彩虹。",
        PropertyList({Property("r", kPropertyTypeInteger, -1, -1, 255),
                      Property("g", kPropertyTypeInteger, -1, -1, 255),
                      Property("b", kPropertyTypeInteger, -1, -1, 255),
                      Property("level", kPropertyTypeInteger, -1, -1, 8),
                      Property("cap", kPropertyTypeInteger, -1, -1, 255),
                      Property("color_name", kPropertyTypeString, std::string(""))}),
        [engine](const PropertyList& props) -> ReturnValue {
            bool touched = false;
            bool ok = true;
            const int r = props["r"].value<int>();
            const int g = props["g"].value<int>();
            const int b = props["b"].value<int>();
            if (r >= 0 && g >= 0 && b >= 0) {
                engine->SetColor(r, g, b);
                touched = true;
            }
            const int level = props["level"].value<int>();
            if (level >= 0) {
                engine->SetBrightnessLevel(level);
                touched = true;
            }
            const int cap = props["cap"].value<int>();
            if (cap >= 0) {
                engine->SetBrightnessCap(cap);
                touched = true;
            }
            const std::string name = props["color_name"].value<std::string>();
            if (!name.empty()) {
                ok = engine->SetColorByName(name);
                touched = true;
            }
            return touched && ok;
        });

    /* 本地专用：调参类，语音用不到；腾出云端 32 工具名额（POV-03 §云端工具预算） */
    mcp_server.AddUserOnlyTool(
        "self.pov.set_timing",
        "调整列数与列间隔（列间隔越小，挥动时每列越窄）：columns 8-64，interval_ms 2-20。",
        PropertyList({Property("columns", kPropertyTypeInteger, -1, -1, DEEP_DOG_POV_MAX_COLS),
                      Property("interval_ms", kPropertyTypeInteger, -1, -1,
                               DEEP_DOG_POV_MAX_COLUMN_INTERVAL_MS)}),
        [engine](const PropertyList& props) -> ReturnValue {
            const int columns = props["columns"].value<int>();
            const int interval = props["interval_ms"].value<int>();
            if (columns < 0 && interval < 0) {
                return false;
            }
            return engine->SetTiming(columns, interval);
        });

    mcp_server.AddUserOnlyTool(
        "self.pov.configure",
        "现场校正：row_offset 0-48；flip_rows/flip_cols -1不变 0否 1是；band_len 线宽(默认32)。",
        PropertyList({Property("row_offset", kPropertyTypeInteger, -1, -1, 48),
                      Property("flip_rows", kPropertyTypeInteger, -1, -1, 1),
                      Property("flip_cols", kPropertyTypeInteger, -1, -1, 1),
                      Property("band_len", kPropertyTypeInteger, -1, -1, DEEP_DOG_POV_MAX_ROWS)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->Configure(props["row_offset"].value<int>(),
                                     props["flip_rows"].value<int>(),
                                     props["flip_cols"].value<int>(),
                                     props["band_len"].value<int>());
        });

    mcp_server.AddUserOnlyTool(
        "self.pov.set_swing",
        "摆动方向识别（避免回程左右镜像）：axis 0=自动 1=x 2=y 3=z；"
        "invert -1不变 0否 1反向；enable -1不变 0关 1开。",
        PropertyList({Property("axis", kPropertyTypeInteger, -1, -1, 3),
                      Property("invert", kPropertyTypeInteger, -1, -1, 1),
                      Property("enable", kPropertyTypeInteger, -1, -1, 1)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->SetSwing(props["axis"].value<int>(), props["invert"].value<int>(),
                                    props["enable"].value<int>());
        });

    mcp_server.AddUserOnlyTool(
        "self.pov.set_trigger",
        "挥动触发同步（换向才画一帧，静止熄灭；仅 text/clock/face/image 生效，dot/surface 连续扫描）："
        "enable -1不变 0关 1开；axis 0=自动 1=x 2=y 3=z；min_dps 最小角速度 10-200（-1不变）；"
        "profile -1不变 0=均匀 1=正弦（默认，中间快两端慢）。",
        PropertyList({Property("enable", kPropertyTypeInteger, -1, -1, 1),
                      Property("axis", kPropertyTypeInteger, -1, -1, 3),
                      Property("min_dps", kPropertyTypeInteger, -1, -1, 200),
                      Property("profile", kPropertyTypeInteger, -1, -1, 1)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->SetTrigger(props["enable"].value<int>(), props["axis"].value<int>(),
                                      props["min_dps"].value<int>(),
                                      props["profile"].value<int>());
        });

    mcp_server.AddTool(
        "self.pov.show_text",
        "显示一段文字（大写字母/数字，最多8个字符）。Show text on POV.",
        PropertyList({Property("text", kPropertyTypeString)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->ShowText(props["text"].value<std::string>());
        });

    mcp_server.AddTool(
        "self.pov.show_icon",
        "显示内置图案：花/flower、心/heart、星/star、太阳/sun、彩虹/rainbow、鱼/fish、"
        "笑脸/smiley、爪印/paw、奖杯/trophy。",
        PropertyList({Property("name", kPropertyTypeString)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->ShowIcon(props["name"].value<std::string>());
        });

    mcp_server.AddUserOnlyTool(
        "self.pov.show_bitmap",
        "显示 64x64 单色位图：data 为 1024 个 hex 字符（行优先，1=亮）。",
        PropertyList({Property("data", kPropertyTypeString)}),
        [engine](const PropertyList& props) -> ReturnValue {
            if (engine->ShowBitmap(props["data"].value<std::string>())) {
                return true;
            }
            return engine->LastError();
        });

    mcp_server.AddTool(
        "self.pov.game_start",
        "开始一局彩球消消乐（静态 1 维，不挥动也能玩）：球从远端爬向近端；total 5-25（默认25），speed 1-5（默认2）。",
        PropertyList({Property("total", kPropertyTypeInteger, 25, 5, 25),
                      Property("speed", kPropertyTypeInteger, 2, 1, 5)}),
        [engine](const PropertyList& props) -> ReturnValue {
            engine->GameStart(props["total"].value<int>(), props["speed"].value<int>());
            return engine->GameStatusJson();
        });

    mcp_server.AddTool(
        "self.pov.game_shoot",
        "发射一颗同色彩球（会飞向最近球），color=红/绿/蓝（或英文）。立即返回 result=fire/busy。",
        PropertyList({Property("color", kPropertyTypeString)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->GameShoot(props["color"].value<std::string>());
        });

    mcp_server.AddTool(
        "self.pov.game_set_speed",
        "设置消消乐速度档 1-5（1 最慢，5 最快）。",
        PropertyList({Property("level", kPropertyTypeInteger, 1, 5)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->GameSetSpeed(props["level"].value<int>());
        });

    mcp_server.AddTool(
        "self.pov.game_status",
        "读取消消乐战况：active/won/lost/cleared/total/speed/nearest_row/colors/shot/last_result。",
        PropertyList(),
        [engine](const PropertyList&) -> ReturnValue { return engine->GameStatusJson(); });

    mcp_server.AddTool(
        "self.pov.next_mode",
        "切到下一个模式（教学模式→娱乐模式顺序循环），返回新模式的名称。",
        PropertyList(),
        [engine](const PropertyList&) -> ReturnValue { return engine->NextModeJson(); });

    mcp_server.AddTool(
        "self.pov.prev_mode",
        "切回上一个模式（与 next_mode 相反），返回模式的名称。",
        PropertyList(),
        [engine](const PropertyList&) -> ReturnValue { return engine->PrevModeJson(); });

    mcp_server.AddTool(
        "self.pov.show_words",
        "把一段英文按页循环显示在棒子上（每页最多8个字符，优先按空格断词）。",
        PropertyList({Property("text", kPropertyTypeString),
                      Property("page_ms", kPropertyTypeInteger, 1200, 400, 5000)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->ShowWords(props["text"].value<std::string>(),
                                     props["page_ms"].value<int>());
        });

    mcp_server.AddTool(
        "self.pov.show_judge",
        "在棒子上显示判分结果：ok=true 绿勾，false 红叉，约1.5秒后恢复原模式。",
        PropertyList({Property("ok", kPropertyTypeBoolean, true)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->ShowJudge(props["ok"].value<bool>());
        });

    mcp_server.AddTool(
        "self.pov.word_start",
        "开始一局猜单词：返回英文单词与中文意思（中文只用于判分，不要提前告诉学生）。",
        PropertyList(),
        [engine](const PropertyList&) -> ReturnValue { return engine->WordStart(); });

    mcp_server.AddTool(
        "self.pov.word_answer",
        "提交学生对猜单词的中文回答：correct=true/false。返回 result=next/retry/reveal 与下一词。",
        PropertyList({Property("correct", kPropertyTypeBoolean, false)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->WordAnswer(props["correct"].value<bool>());
        });

    mcp_server.AddTool(
        "self.pov.word_next",
        "猜单词讲解完毕后换下一个单词。",
        PropertyList(),
        [engine](const PropertyList&) -> ReturnValue { return engine->WordNext(); });

    mcp_server.AddTool(
        "self.pov.word_status",
        "读取猜单词战况：active/round/score/streak/word/revealed（未揭示时不返回中文意思）。",
        PropertyList(),
        [engine](const PropertyList&) -> ReturnValue { return engine->WordStatusJson(); });

    mcp_server.AddTool(
        "self.pov.word_stop",
        "结束猜单词游戏。",
        PropertyList(),
        [engine](const PropertyList&) -> ReturnValue { return engine->WordStop(); });

    mcp_server.AddTool(
        "self.pov.set_sound",
        "识音亮灯映射：source -1不变 0=音量（默认） 1=音高；gain 50-300（-1不变）。",
        PropertyList({Property("source", kPropertyTypeInteger, -1, -1, 1),
                      Property("gain", kPropertyTypeInteger, -1, -1, 300)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->SetSound(props["source"].value<int>(), props["gain"].value<int>());
        });

    mcp_server.AddTool(
        "self.pov.set_show",
        "动感秀效果：effect 0=彩虹行波 1=心跳扩散 2=对撞火花 3=双向旋涡 4=流星雨 5=呼吸虹彩 "
        "6=追逐流光 7=彗星往返 8=心跳涟漪 9=萤火虫 10=剧院跑灯 11=闪电；-1=自动轮换（默认）。",
        PropertyList({Property("effect", kPropertyTypeInteger, -1, -1,
                               DEEP_DOG_POV_SHOW_EFFECT_COUNT - 1)}),
        [engine](const PropertyList& props) -> ReturnValue {
            return engine->SetShow(props["effect"].value<int>());
        });

    ESP_LOGI(TAG, "registered self.pov.* MCP tools");
}

#else

void RegisterPovMcpTools(McpServer&, PovEngine*) {}

#endif  // DEEP_DOG_POV_ENABLE
