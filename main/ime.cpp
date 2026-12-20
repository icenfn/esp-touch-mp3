#include "ime.hpp"
#include "core.hpp"
#include "storage.hpp"
#include "fonts.hpp"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>

namespace mp3 {
namespace {
constexpr uint32_t IME_SURFACE = 0x292E35;
constexpr uint32_t IME_TEXT = 0xF2F4F8;
lv_obj_t *panel = nullptr, *keys = nullptr, *candidates_row = nullptr, *composition_label = nullptr, *target = nullptr;
bool chinese = true, nine = false, numeric = false, uppercase = false;
std::string composition;
std::vector<std::pair<std::string, std::string>> dictionary;
std::vector<std::string> candidates;
std::string last_key;
uint32_t last_tick = 0;
size_t tap_index = 0;
void refresh_candidates();
void rebuild_keys();
const char *WORDS =
    "a 啊\nai 爱\nan 安\nba 吧\nbai 白\nban 半\nbang 帮\nbao 包\nbei 北\nben 本\nbi 比\nbian 边\nbiao 表\nbu 不\nca 擦\ncai 才\ncan 参\nce 测\ncha 茶\nchai 柴\nchang 长\nchang 常\nche 车\ncheng 城\nchi 吃\nchu 出\nchuan 传\nchuang 窗\nci 次\ncong 从\ncun 存\nda 大\ndai 带\ndan 单\ndang 当\ndao 到\nde 的\ndeng 等\ndi 地\ndian 电\nding 定\ndong 东\ndou 都\ndu 度\nduan 段\ndui 对\nduo 多\ne 额\nen 嗯\ner 儿\nfa 发\nfan 反\nfang 放\nfei 飞\nfen 分\nfeng 风\nfu 复\ngai 改\ngan 感\ngang 刚\ngao 高\nge 歌\nge 个\nge 曲\ngequ 歌曲\ngequ 歌单\ngei 给\ngen 跟\ngeng 更\ngong 工\ngou 够\ngu 古\nguan 关\nguang 光\ngui 归\nguo 过\nhai 海\nhan 汉\nhang 行\nhao 好\nhe 和\nhei 黑\nhen 很\nhong 红\nhou 后\nhu 湖\nhua 花\nhuai 怀\nhuan 欢\nhuang 黄\nhui 回\nhui 会\nhun 混\nhuo 活\nji 记\nji 几\njia 家\njian 间\njiang 江\njiao 叫\njie 界\njin 今\njing 静\njiu 久\nju 局\njuan 卷\njue 觉\njun 军\nka 卡\nkai 开\nkan 看\nkang 康\nkao 靠\nke 可\nken 肯\nkong 空\nkou 口\nku 酷\nkuai 快\nkuan 宽\nkui 葵\nkun 困\nkuo 扩\nla 啦\nlai 来\nlan 蓝\nlang 浪\nlao 老\nle 了\nlei 类\nleng 冷\nli 里\nlian 连\nliang 两\nliao 聊\nlie 列\nlin 林\nling 零\nliu 流\nlong 龙\nlou 楼\nlu 路\nluan 乱\nlun 轮\nluo 落\nluyin 录音\nma 吗\nmai 买\nman 慢\nmang 忙\nmao 猫\nme 么\nmei 美\nmen 门\nmeng 梦\nmi 米\nmian 面\nmiao 秒\nmin 民\nming 名\nmo 默\nmou 某\nmu 木\nna 那\nnai 耐\nnan 南\nnang 囊\nnao 脑\nne 呢\nnei 内\nnen 嫩\nneng 能\nni 你\nnihao 你好\nnian 年\nniang 娘\nniao 鸟\nnie 捏\nnin 您\nning 宁\nniu 牛\nnong 农\nnu 努\nnuan 暖\nnuo 诺\nnv 女\no 哦\nou 欧\npa 怕\npai 拍\npan 盘\npang 旁\npao 跑\npei 配\npen 喷\npeng 朋\npi 皮\npian 篇\npiao 飘\npie 撇\npin 品\nping 平\npo 破\npou 剖\npu 普\nqi 起\nqian 前\nqiang 强\nqiao 桥\nqie 切\nqin 亲\nqing 清\nqiong 穷\nqiu 秋\nqu 曲\nquan 全\nque 确\nqun 群\nran 然\nrang 让\nrao 绕\nre 热\nren 人\nreng 仍\nri 日\nrong 容\nrou 柔\nru 如\nruan 软\nrui 瑞\nrun 润\nruo 若\nsa 撒\nsai 赛\nsan 三\nsang 桑\nsao 扫\nse 色\nsen 森\nseng 僧\nsha 沙\nshai 晒\nshan 山\nshang 上\nshao 少\nshe 设\nshei 谁\nshen 深\nsheng 生\nshi 是\nshi 时\nshijian 时间\nshou 收\nshoucang 收藏\nshu 书\nshua 刷\nshuai 帅\nshuan 栓\nshuang 双\nshui 水\nshun 顺\nshuo 说\nsi 四\nsong 松\nsou 搜\nsu 苏\nsuan 算\nsui 随\nsun 孙\nsuo 所\nta 他\ntai 太\ntan 谈\ntang 堂\ntao 涛\nte 特\nteng 腾\nti 题\ntian 天\ntiao 条\ntie 铁\nting 听\ntong 同\ntou 头\ntu 图\ntuan 团\ntui 退\ntun 吞\ntuo 拖\nwa 哇\nwai 外\nwan 晚\nwang 忘\nwei 为\nwen 文\nweng 翁\nwo 我\nwu 无\nxi 西\nxia 下\nxian 先\nxiang 想\nxiao 小\nxie 写\nxin 心\nxing 星\nxiong 雄\nxiu 休\nxu 许\nxuan 选\nxue 雪\nxun 寻\nya 呀\nyan 言\nyang 阳\nyao 要\nye 夜\nyi 一\nyin 音\nying 影\nyinyue 音乐\nyo 哟\nyong 用\nyou 有\nyu 雨\nyuan 远\nyue 月\nyue 乐\nyun 云\nza 杂\nzai 在\nzan 赞\nzang 藏\nzao 早\nze 则\nzei 贼\nzen 怎\nzeng 增\nzha 炸\nzhai 摘\nzhan 站\nzhang 张\nzhao 找\nzhe 这\nzhen 真\nzheng 正\nzhi 知\nzhong 中\nzhongguo 中国\nzhou 周\nzhu 住\nzhua 抓\nzhuai 拽\nzhuan 转\nzhuang 装\nzhui 追\nzhun 准\nzhuo 桌\nzi 字\nzong 总\nzou 走\nzu 组\nzuan 钻\nzui 最\nzun 尊\nzuo 做\n";
void parse_dictionary(const std::string &text) {
    std::istringstream lines(text);
    std::string line, key, value;
    while (dictionary.size() < 6000 && std::getline(lines, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream in(line);
        if (!(in >> key >> value) || key.size() > 32 || value.size() > 96) continue;
        if (std::all_of(key.begin(), key.end(), [](char c) { return c >= 'a' && c <= 'z'; })) dictionary.emplace_back(key, value);
    }
}
void key_press(const std::string &key);
lv_obj_t *key_button(lv_obj_t *parent, const std::string &text, int width, const std::string &value = "") {
    auto b = lv_button_create(parent);
    lv_obj_set_size(b, width, 32);
    lv_obj_set_style_bg_color(b, lv_color_hex(IME_SURFACE), 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_radius(b, 7, 0);
    auto l = lv_label_create(b); lv_label_set_text(l, text.c_str());
    lv_obj_set_style_text_font(l, ui_font(), 0); lv_obj_set_style_text_color(l, lv_color_hex(IME_TEXT), 0);
    lv_obj_center(l);
    auto data = new std::string(value.empty() ? text : value);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { key_press(*static_cast<std::string *>(lv_event_get_user_data(e))); }, LV_EVENT_CLICKED, data);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { delete static_cast<std::string *>(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, data);
    return b;
}
lv_obj_t *row(lv_obj_t *parent) {
    auto r = lv_obj_create(parent); lv_obj_remove_style_all(r);
    lv_obj_set_size(r, 400, 34); lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 3, 0); return r;
}
void refresh_candidates() {
    lv_obj_clean(candidates_row); candidates.clear();
    std::string hint = composition.empty() ? (numeric ? "数字 / 符号" : chinese ? "拼音候选 · 可左右滑动" : "English") : composition;
    lv_label_set_text(composition_label, hint.c_str());
    if (composition.empty() || !chinese || numeric) return;
    // Exact matches first, then prefix matches. Order within each group is dictionary order.
    for (bool exact : {true, false}) for (auto &entry : dictionary) {
        auto code = nine ? t9(entry.first) : entry.first;
        bool match = exact ? code == composition : code != composition && code.rfind(composition, 0) == 0;
        if (!match || candidates.size() >= 36 || std::find(candidates.begin(), candidates.end(), entry.second) != candidates.end()) continue;
        candidates.push_back(entry.second);
    }
    for (size_t i = 0; i < candidates.size(); ++i) {
        auto b = lv_button_create(candidates_row); lv_obj_set_size(b, LV_SIZE_CONTENT, 33);
        lv_obj_set_style_bg_color(b, lv_color_hex(IME_SURFACE), 0); lv_obj_set_style_pad_ver(b, 4, 0);
        auto l = lv_label_create(b); lv_label_set_text(l, candidates[i].c_str());
        lv_obj_set_style_text_font(l, ui_font(), 0); lv_obj_set_style_text_color(l, lv_color_hex(IME_TEXT), 0);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            size_t i = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            if (target && i < candidates.size()) lv_textarea_add_text(target, candidates[i].c_str());
            composition.clear(); refresh_candidates();
        }, LV_EVENT_CLICKED, reinterpret_cast<void *>(i));
    }
}
void key_press(const std::string &key) {
    if (!target) return;
    if (key == "hide") { ime_hide(); return; }
    if (key == "lang") { chinese = !chinese; composition.clear(); numeric = false; rebuild_keys(); return; }
    if (key == "layout") { nine = !nine; composition.clear(); numeric = false; rebuild_keys(); return; }
    if (key == "num") { numeric = !numeric; composition.clear(); rebuild_keys(); return; }
    if (key == "shift") { uppercase = !uppercase; rebuild_keys(); return; }
    if (key == "back") {
        if (!composition.empty()) composition.pop_back(); else lv_textarea_delete_char(target);
        last_key.clear(); refresh_candidates(); return;
    }
    if (key == "done") {
        if (!composition.empty()) { lv_textarea_add_text(target, composition.c_str()); composition.clear(); refresh_candidates(); }
        auto t = target; ime_hide(); lv_obj_send_event(t, LV_EVENT_READY, nullptr); return;
    }
    if (key == "space") {
        if (!composition.empty()) { lv_textarea_add_text(target, candidates.empty() ? composition.c_str() : candidates[0].c_str()); composition.clear(); }
        else lv_textarea_add_text(target, " ");
        last_key.clear(); refresh_candidates(); return;
    }
    if (chinese && !numeric && ((key.size() == 1 && key[0] >= 'a' && key[0] <= 'z') || (nine && key.size() > 1))) {
        if (composition.size() < 32) composition += nine ? t9(key).substr(0, 1) : key;
        refresh_candidates(); return;
    }
    if (nine && !chinese && !numeric && key.size() > 1) {
        uint32_t now = lv_tick_get();
        if (last_key == key && now - last_tick < 800) { lv_textarea_delete_char(target); tap_index = (tap_index + 1) % key.size(); }
        else tap_index = 0;
        char c[] = {key[tap_index], 0}; if (uppercase) c[0] = std::toupper(c[0]);
        lv_textarea_add_text(target, c); last_key = key; last_tick = now; return;
    }
    std::string insert = key;
    if (uppercase) for (auto &c : insert) c = std::toupper(static_cast<unsigned char>(c));
    lv_textarea_add_text(target, insert.c_str()); last_key.clear();
}
void rebuild_keys() {
    lv_obj_clean(keys);
    if (numeric) {
        for (auto text : {"1234567890", "-/:._@+()", "[],'!?=;"}) {
            auto r = row(keys);
            for (char c : std::string(text)) key_button(r, std::string(1, c), 35);
        }
    } else if (nine) {
        for (auto list : {std::vector<const char *>{"abc", "def", "ghi"}, {"jkl", "mno", "pqrs"}, {"tuv", "wxyz", "'"}}) {
            auto r = row(keys); for (auto text : list) key_button(r, text, 120);
        }
    } else {
        for (auto text : {"qwertyuiop", "asdfghjkl", "zxcvbnm"}) {
            auto r = row(keys);
            for (char c : std::string(text)) {
                std::string value(1, c), label = value;
                if (!chinese && uppercase) label[0] = std::toupper(c);
                key_button(r, label, 35, value);
            }
        }
    }
    auto r = row(keys);
    key_button(r, chinese ? "中/En" : "En/中", 63, "lang");
    key_button(r, nine ? "26键" : "9键", 50, "layout");
    key_button(r, numeric ? "字母" : "123", 47, "num");
    key_button(r, LV_SYMBOL_UP, 29, "shift");
    key_button(r, "空格", 58, "space");
    key_button(r, LV_SYMBOL_BACKSPACE, 46, "back");
    key_button(r, "完成", 58, "done");
    refresh_candidates();
}
}
void ime_init() {
    dictionary.clear(); parse_dictionary(WORDS);
    panel = lv_obj_create(lv_layer_top());
    lv_obj_set_size(panel, 410, 242); lv_obj_align(panel, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x191C20), 0);
    lv_obj_set_style_text_color(panel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(panel, ui_font(), 0);
    lv_obj_set_style_border_width(panel, 0, 0); lv_obj_set_style_pad_all(panel, 4, 0);
    lv_obj_set_style_radius(panel, 0, 0); lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    composition_label = lv_label_create(panel); lv_obj_set_pos(composition_label, 8, 0);
    lv_obj_set_style_text_font(composition_label, ui_font(14), 0);
    auto hide = key_button(panel, LV_SYMBOL_DOWN, 35, "hide"); lv_obj_set_pos(hide, 362, 0);
    candidates_row = lv_obj_create(panel); lv_obj_remove_style_all(candidates_row);
    lv_obj_set_pos(candidates_row, 0, 33); lv_obj_set_size(candidates_row, 400, 36);
    lv_obj_set_flex_flow(candidates_row, LV_FLEX_FLOW_ROW); lv_obj_set_scroll_dir(candidates_row, LV_DIR_HOR);
    lv_obj_set_style_pad_column(candidates_row, 5, 0);
    keys = lv_obj_create(panel); lv_obj_remove_style_all(keys);
    lv_obj_set_pos(keys, 0, 73); lv_obj_set_size(keys, 400, 155);
    lv_obj_set_flex_flow(keys, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(keys, 3, 0);
    rebuild_keys(); lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
}
void ime_load_dictionary() { dictionary.clear(); parse_dictionary(WORDS); parse_dictionary(storage.read_text("/sdcard/System/pinyin.tsv", 512 * 1024)); }
void ime_show(lv_obj_t *textarea) {
    if (!panel) return;
    if (target != textarea) { composition.clear(); last_key.clear(); }
    target = textarea; lv_obj_remove_flag(panel, LV_OBJ_FLAG_HIDDEN); lv_obj_move_foreground(panel); refresh_candidates();
}
void ime_hide() { if (panel) lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN); composition.clear(); last_key.clear(); }
void ime_attach(lv_obj_t *textarea) {
    lv_obj_set_style_text_font(textarea, ui_font(), 0);
    lv_obj_set_style_text_color(textarea, lv_color_hex(IME_TEXT), 0);
    lv_obj_set_style_bg_color(textarea, lv_color_hex(IME_SURFACE), 0);
    lv_obj_set_style_border_color(textarea, lv_color_hex(0x596273), 0);
    lv_obj_set_style_radius(textarea, 14, 0);
    lv_obj_set_style_pad_hor(textarea, 12, 0);
    lv_obj_add_event_cb(textarea, [](lv_event_t *e) { ime_show(static_cast<lv_obj_t *>(lv_event_get_target(e))); }, LV_EVENT_FOCUSED, nullptr);
    lv_obj_add_event_cb(textarea, [](lv_event_t *e) { ime_show(static_cast<lv_obj_t *>(lv_event_get_target(e))); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(textarea, [](lv_event_t *e) {
        if (target == lv_event_get_target(e)) { target = nullptr; ime_hide(); }
    }, LV_EVENT_DELETE, nullptr);
}
}
