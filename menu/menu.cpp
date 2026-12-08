#define IMGUI_DEFINE_MATH_OPERATORS
#include "menu.hpp"

#include "assets.hpp"
#include "icons.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <numeric>
#include <unordered_map>

namespace blossom::detail {

using Value = std::variant<bool, float, int, unsigned, std::string, Keybind, Color, Range>;

enum Font { Small, Caption, Body, Heading, Title, IconSmall, IconMedium, IconBadge, IconLarge, IconHero, FontCount };
constexpr float fontSizes[FontCount] = {11.0f, 13.0f, 14.0f, 16.0f, 20.0f, 12.0f, 16.0f, 18.0f, 20.0f, 32.0f};

enum class Easing { Linear, Sine, Quad, Cubic, Quart, Quint, Exponential, Circular, Back, Elastic, Bounce };
const std::vector<std::string> easingNames{"Linear", "Sine", "Quad", "Cubic", "Quart", "Quint", "Exponential", "Circular", "Back", "Elastic", "Bounce"};

enum Slot { Accent, Background, Sidebar, ElementFill, Field, Divider, Outline, SectionOutline, Text, Unselected, ValueText, Subtitle, Inactive, Risky, Warning, SlotCount };
constexpr Color Theme::* themeSlots[SlotCount] = {
    &Theme::accent, &Theme::background, &Theme::sidebar, &Theme::element, &Theme::field,
    &Theme::divider, &Theme::outline, &Theme::sectionOutline, &Theme::text, &Theme::unselected,
    &Theme::valueText, &Theme::subtitle, &Theme::inactive, &Theme::risky, &Theme::warning};
constexpr const char* slotNames[SlotCount] = {
    "Accent", "Background", "Sidebar", "Element", "Field", "Divider", "Outline", "Section Outline",
    "Text Color", "Unselected", "Value Text", "Subtitle", "Inactive", "Risky", "Warning"};

struct Preset {
    const char* name;
    int accent[3];
    int background[3];
    int sidebar[3];
    int element[3];
    int field[3];
    int outline[3];
    int sectionOutline[3];
    int text[3];
    int unselected[3];
};

constexpr Preset presets[] = {
    {"Blossom", {255, 176, 196}, {15, 14, 17}, {11, 10, 13}, {28, 27, 32}, {16, 15, 19}, {58, 54, 62}, {50, 47, 54}, {238, 233, 238}, {138, 131, 142}},
    {"Sakura", {236, 138, 174}, {55, 44, 52}, {50, 39, 47}, {62, 51, 59}, {61, 50, 57}, {81, 71, 80}, {79, 68, 76}, {230, 218, 228}, {146, 134, 146}},
    {"Lavender", {160, 134, 226}, {51, 47, 62}, {44, 40, 55}, {56, 52, 69}, {55, 51, 67}, {73, 69, 84}, {69, 65, 82}, {218, 214, 236}, {130, 126, 150}},
    {"Ocean", {84, 168, 222}, {40, 48, 58}, {35, 43, 53}, {46, 55, 69}, {45, 54, 67}, {65, 70, 81}, {61, 69, 81}, {208, 217, 232}, {118, 126, 146}},
    {"Mint", {100, 206, 174}, {43, 53, 51}, {37, 47, 45}, {51, 62, 60}, {50, 61, 58}, {75, 85, 83}, {70, 81, 79}, {224, 236, 233}, {140, 154, 151}},
    {"Forest", {134, 200, 112}, {46, 51, 45}, {40, 45, 39}, {53, 60, 52}, {52, 59, 50}, {75, 82, 76}, {73, 80, 72}, {227, 235, 226}, {148, 154, 147}},
    {"Amber", {232, 176, 92}, {54, 49, 44}, {48, 43, 38}, {61, 56, 51}, {60, 55, 49}, {83, 79, 73}, {82, 77, 72}, {236, 231, 223}, {152, 147, 140}},
    {"Ember", {236, 116, 76}, {55, 45, 43}, {50, 40, 38}, {61, 51, 49}, {60, 50, 47}, {82, 72, 70}, {80, 70, 68}, {236, 225, 220}, {152, 141, 139}},
    {"Midnight", {118, 134, 236}, {30, 31, 40}, {23, 24, 33}, {37, 37, 47}, {36, 36, 45}, {57, 57, 65}, {51, 52, 62}, {214, 214, 229}, {132, 135, 156}},
    {"Mono", {230, 230, 234}, {50, 49, 52}, {44, 43, 46}, {58, 57, 60}, {57, 56, 58}, {80, 79, 84}, {76, 75, 78}, {238, 238, 242}, {152, 152, 158}},
    {"Classic", {113, 153, 212}, {48, 49, 58}, {42, 43, 52}, {56, 56, 68}, {55, 55, 66}, {73, 74, 83}, {72, 73, 82}, {221, 221, 236}, {136, 136, 152}},
};

constexpr float sidebarWidth = 141.0f;
constexpr float padding = 10.0f;
constexpr float inset = 11.0f;
constexpr float gap = 6.0f;
constexpr float rowHeight = 16.0f;
constexpr float fieldHeight = 25.0f;
constexpr float buttonHeight = 26.0f;
constexpr float itemHeight = 24.0f;
constexpr float sectionGap = 12.0f;
constexpr float labelHeight = 22.0f;
constexpr ImVec2 minimumSize{520.0f, 380.0f};

ImVec4 rgb(const int c[3]) {
    return ImVec4(c[0] / 255.0f, c[1] / 255.0f, c[2] / 255.0f, 1.0f);
}

ImVec4 scaled(const ImVec4& c, float f) {
    return ImVec4(c.x * f, c.y * f, c.z * f, c.w);
}

ImVec4 toned(const ImVec4& c, float saturation, float brightness) {
    float h, s, v;
    ImGui::ColorConvertRGBtoHSV(c.x, c.y, c.z, h, s, v);
    ImVec4 out = c;
    ImGui::ColorConvertHSVtoRGB(h, ImSaturate(s * saturation), v * brightness, out.x, out.y, out.z);
    return out;
}

ImVec4 shaded(const ImVec4& c) {
    return toned(c, 1.25f, 0.72f);
}

ImVec4 lit(const ImVec4& c) {
    return toned(c, 1.07f, 0.965f);
}

ImVec4 dimmed(const ImVec4& c) {
    return toned(c, 1.25f, 0.78f);
}

ImVec4 offset(const ImVec4& c, float r, float g, float b) {
    return ImVec4(c.x + r / 255.0f, c.y + g / 255.0f, c.z + b / 255.0f, c.w);
}

Theme makeTheme(const Preset& p) {
    Theme t;
    t.accent.value = rgb(p.accent);
    t.background.value = rgb(p.background);
    t.sidebar.value = rgb(p.sidebar);
    t.element.value = rgb(p.element);
    t.field.value = rgb(p.field);
    t.divider.value = offset(t.element.value, -3.0f, -3.0f, -4.0f);
    t.outline.value = rgb(p.outline);
    t.outline.value.w = 0.0f;
    t.sectionOutline.value = rgb(p.sectionOutline);
    t.sectionOutline.value.w = 0.0f;
    t.text.value = rgb(p.text);
    t.unselected.value = rgb(p.unselected);
    t.valueText.value = scaled(t.unselected.value, 0.84f);
    t.subtitle.value = scaled(t.unselected.value, 0.87f);
    t.inactive.value = scaled(t.unselected.value, 0.74f);
    t.risky.value = ImVec4(0.98f, 0.84f, 0.20f, 1.0f);
    t.warning.value = ImVec4(0.96f, 0.24f, 0.24f, 1.0f);
    return t;
}

float ease(Easing style, float t) {
    t = ImSaturate(t);
    const float u = 1.0f - t;
    switch (style) {
    case Easing::Linear: return t;
    case Easing::Sine: return std::sin(t * IM_PI * 0.5f);
    case Easing::Quad: return 1.0f - u * u;
    case Easing::Cubic: return 1.0f - u * u * u;
    case Easing::Quart: return 1.0f - u * u * u * u;
    case Easing::Quint: return 1.0f - u * u * u * u * u;
    case Easing::Exponential: return t >= 1.0f ? 1.0f : 1.0f - std::pow(2.0f, -10.0f * t);
    case Easing::Circular: return std::sqrt(1.0f - u * u);
    case Easing::Back: return 1.0f - u * u * (2.70158f * u - 1.70158f);
    case Easing::Elastic: return t <= 0.0f || t >= 1.0f ? t : std::pow(2.0f, -10.0f * t) * std::sin((t * 10.0f - 0.75f) * IM_PI * 2.0f / 3.0f) + 1.0f;
    case Easing::Bounce: {
        const float n = 7.5625f;
        const float d = 2.75f;
        if (t < 1.0f / d) return n * t * t;
        if (t < 2.0f / d) return n * (t - 1.5f / d) * (t - 1.5f / d) + 0.75f;
        if (t < 2.5f / d) return n * (t - 2.25f / d) * (t - 2.25f / d) + 0.9375f;
        return n * (t - 2.625f / d) * (t - 2.625f / d) + 0.984375f;
    }
    }
    return t;
}

ImVec4 resolve(const Color& c, float time) {
    ImVec4 v = c.value;
    if (c.rainbow) {
        float h, s, b;
        ImGui::ColorConvertRGBtoHSV(v.x, v.y, v.z, h, s, b);
        ImGui::ColorConvertHSVtoRGB(std::fmod(time * 0.2f, 1.0f), ImMax(s, 0.55f), ImMax(b, 0.75f), v.x, v.y, v.z);
    }
    if (c.fading)
        v.w *= 0.5f + 0.5f * std::sin(time * 3.0f);
    return v;
}

const char* keyLabel(ImGuiKey key) {
    switch (key) {
    case ImGuiKey_None: return "None";
    case ImGuiKey_MouseLeft: return "LMB";
    case ImGuiKey_MouseRight: return "RMB";
    case ImGuiKey_MouseMiddle: return "MMB";
    case ImGuiKey_MouseX1: return "MB4";
    case ImGuiKey_MouseX2: return "MB5";
    case ImGuiKey_LeftShift: return "LShift";
    case ImGuiKey_RightShift: return "RShift";
    case ImGuiKey_LeftCtrl: return "LCtrl";
    case ImGuiKey_RightCtrl: return "RCtrl";
    case ImGuiKey_LeftAlt: return "LAlt";
    case ImGuiKey_RightAlt: return "RAlt";
    default: return ImGui::GetKeyName(key);
    }
}

int resizeString(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* text = static_cast<std::string*>(data->UserData);
        text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = text->data();
    }
    return 0;
}

enum class Kind { Row, Slider, Range, Dropdown, Textbox, Button, Label, Divider, List };

struct Element {
    Kind kind = Kind::Row;
    ImGuiID id = 0;
    std::string label;
    std::string hint;
    std::string tooltip;
    std::string flag;
    std::string keyFlag;
    std::string keyName;
    std::vector<std::string> colorFlags;
    std::function<void()> action;
    std::function<void()> changed;
    bool* toggle = nullptr;
    Keybind* key = nullptr;
    Keybind fallback;
    std::vector<Color*> colors;
    std::vector<Element> popup;
    float* value = nullptr;
    Range* range = nullptr;
    float min = 0.0f;
    float max = 1.0f;
    float step = 1.0f;
    std::string format = "%.0f";
    std::vector<std::string> options;
    std::vector<std::string>* items = nullptr;
    int* index = nullptr;
    unsigned* mask = nullptr;
    std::string* text = nullptr;
    const bool* dependency = nullptr;
    ButtonStyle style = ButtonStyle::Normal;
    bool searchable = false;
    bool joined = false;
    bool stretch = false;
    float scroll = 0.0f;
    float scrollTarget = 0.0f;

    Element& bind(Keybind& k, std::string_view name) { key = &k; fallback = k; keyName = name; return *this; }
    Element& color(Color& c) { colors.push_back(&c); return *this; }
    Element& tip(std::string_view t) { tooltip = t; return *this; }
    Element& when(const bool& d) { dependency = &d; return *this; }
    Element& join() { joined = true; return *this; }
    Element& fill() { stretch = true; return *this; }
    Element& notify(std::function<void()> callback) { changed = std::move(callback); return *this; }

    const std::vector<std::string>& choices() const { return items ? *items : options; }
};

Element toggle(std::string_view label, bool& value) {
    Element e;
    e.label = label;
    e.toggle = &value;
    return e;
}

Element row(std::string_view label) {
    Element e;
    e.label = label;
    return e;
}

Element slider(std::string_view label, float& value, float min, float max, std::string_view format, float step = 1.0f) {
    Element e;
    e.kind = Kind::Slider;
    e.label = label;
    e.value = &value;
    e.min = min;
    e.max = max;
    e.step = step;
    e.format = format;
    return e;
}

Element range(std::string_view label, Range& value, float min, float max, std::string_view format, float step = 1.0f) {
    Element e = slider(label, value.low, min, max, format, step);
    e.kind = Kind::Range;
    e.range = &value;
    return e;
}

Element dropdown(std::string_view label, int& index, std::vector<std::string> options) {
    Element e;
    e.kind = Kind::Dropdown;
    e.label = label;
    e.index = &index;
    e.options = std::move(options);
    return e;
}

Element multi(std::string_view label, unsigned& mask, std::vector<std::string> options) {
    Element e;
    e.kind = Kind::Dropdown;
    e.label = label;
    e.mask = &mask;
    e.options = std::move(options);
    return e;
}

Element textbox(std::string_view label, std::string& text, std::string_view hint) {
    Element e;
    e.kind = Kind::Textbox;
    e.label = label;
    e.text = &text;
    e.hint = hint;
    return e;
}

Element button(std::string_view label, std::function<void()> action, ButtonStyle style = ButtonStyle::Normal) {
    Element e;
    e.kind = Kind::Button;
    e.label = label;
    e.action = std::move(action);
    e.style = style;
    return e;
}

Element label(std::string_view title, std::string_view description) {
    Element e;
    e.kind = Kind::Label;
    e.label = title;
    e.hint = description;
    return e;
}

Element divider(std::string_view label = {}) {
    Element e;
    e.kind = Kind::Divider;
    e.label = label;
    return e;
}

Element list(std::string_view label, std::vector<std::string>& items, int& index) {
    Element e;
    e.kind = Kind::List;
    e.label = label;
    e.items = &items;
    e.index = &index;
    return e;
}

struct Section {
    std::string title;
    std::string icon;
    std::string subtitle;
    int column = 0;
    float fill = 0.0f;
    std::deque<Element> elements;
    ImGuiID id = 0;
    int home = 0;
    float scroll = 0.0f;
    float scrollTarget = 0.0f;
};

struct Page {
    std::string name;
    std::deque<Section> sections;
    std::vector<int> order;
    float scroll[2] = {};
    float scrollTarget[2] = {};
};

struct Tab {
    std::string category;
    std::string name;
    std::string icon;
    std::deque<Page> pages;
    int page = 0;
};

struct SearchEntry {
    Element* element;
    int tab;
    int page;
    std::string path;
};

struct Tween {
    float from;
    float to;
    float start;
};

struct Toast {
    std::string title;
    std::string body;
    float born;
};

struct Popup {
    enum class Type { None, Dropdown, Keybind, Picker, Panel };

    Type type = Type::None;
    Element* owner = nullptr;
    Color* color = nullptr;
    ImRect anchor;
    float opened = 0.0f;
    float closed = -1.0f;
    bool hovered = false;
    float scroll = 0.0f;
    float scrollTarget = 0.0f;
    std::string query;
};

struct Dialog {
    std::string title;
    std::string body;
    std::function<void()> confirm;
};

struct WheelTarget {
    float* value = nullptr;
    float limit = 0.0f;
    int depth = -1;
};

struct Inbox {
    int verdict = 0;
    std::string verdictMessage;
    int outcome = 0;
    std::string outcomeMessage;
    float progress = -1.0f;
    std::string activity;
};

ImGuiID child(ImGuiID id, int n) {
    return ImHashData(&n, sizeof n, id);
}

ImRect expanded(const ImRect& r, float x, float y) {
    return ImRect(r.Min.x - x, r.Min.y - y, r.Max.x + x, r.Max.y + y);
}

float number(const char*& cursor) {
    char* end = nullptr;
    const float value = std::strtof(cursor, &end);
    cursor = *end == ',' ? end + 1 : end;
    return value;
}

std::string encode(const Reference& r) {
    char buffer[160] = "";
    switch (r.index()) {
    case 0: return *std::get<bool*>(r) ? "1" : "0";
    case 1: std::snprintf(buffer, sizeof buffer, "%g", *std::get<float*>(r)); break;
    case 2: std::snprintf(buffer, sizeof buffer, "%d", *std::get<int*>(r)); break;
    case 3: std::snprintf(buffer, sizeof buffer, "%u", *std::get<unsigned*>(r)); break;
    case 4: return *std::get<std::string*>(r);
    case 5: {
        const Keybind& k = *std::get<Keybind*>(r);
        std::snprintf(buffer, sizeof buffer, "%d,%s", static_cast<int>(k.mode), ImGui::GetKeyName(k.key));
        break;
    }
    case 6: {
        const Color& c = *std::get<Color*>(r);
        std::snprintf(buffer, sizeof buffer, "%g,%g,%g,%g,%d,%d", c.value.x, c.value.y, c.value.z, c.value.w, c.rainbow ? 1 : 0, c.fading ? 1 : 0);
        break;
    }
    case 7: std::snprintf(buffer, sizeof buffer, "%g,%g", std::get<Range*>(r)->low, std::get<Range*>(r)->high); break;
    }
    return buffer;
}

void decode(const Reference& r, const std::string& text) {
    const char* cursor = text.c_str();
    switch (r.index()) {
    case 0: *std::get<bool*>(r) = text == "1"; break;
    case 1: *std::get<float*>(r) = number(cursor); break;
    case 2: *std::get<int*>(r) = static_cast<int>(number(cursor)); break;
    case 3: *std::get<unsigned*>(r) = static_cast<unsigned>(number(cursor)); break;
    case 4: *std::get<std::string*>(r) = text; break;
    case 5: {
        Keybind& k = *std::get<Keybind*>(r);
        k.mode = number(cursor) != 0.0f ? Keybind::Mode::Hold : Keybind::Mode::Toggle;
        k.key = ImGuiKey_None;
        for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key)
            if (std::strcmp(cursor, ImGui::GetKeyName(static_cast<ImGuiKey>(key))) == 0)
                k.key = static_cast<ImGuiKey>(key);
        break;
    }
    case 6: {
        Color& c = *std::get<Color*>(r);
        c.value.x = number(cursor);
        c.value.y = number(cursor);
        c.value.z = number(cursor);
        c.value.w = number(cursor);
        c.rainbow = number(cursor) != 0.0f;
        c.fading = number(cursor) != 0.0f;
        break;
    }
    case 7: {
        Range& range = *std::get<Range*>(r);
        range.low = number(cursor);
        range.high = number(cursor);
        break;
    }
    }
}

template <typename Each>
void eachLine(std::string_view data, Each&& each) {
    while (!data.empty()) {
        const size_t end = data.find('\n');
        std::string_view line = data.substr(0, end);
        data.remove_prefix(end == std::string_view::npos ? data.size() : end + 1);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        const size_t split = line.find('=');
        if (split != std::string_view::npos)
            each(std::string(line.substr(0, split)), std::string(line.substr(split + 1)));
    }
}

struct State {
    Menu& menu;
    float scale = 1.0f;
    ImFont* fonts[FontCount] = {};
    ImDrawList* draw = nullptr;
    float time = 0.0f;
    double started = 0.0;
    float alpha = 1.0f;
    float delta = 0.0f;
    ImVec2 mouse;
    ImVec4 palette[SlotCount] = {};
    ImVec4 paletteFrom[SlotCount] = {};
    float paletteStart = -100.0f;
    bool paletteReady = false;

    ImGuiStorage tweenIndex;
    ImVector<Tween> tweens;

    std::deque<Tab> tabs;
    std::unordered_map<std::string, Reference> references;
    std::deque<Value> owned;
    std::vector<SearchEntry> entries;
    std::vector<Element*> binds;
    Element animations;
    unsigned animationMask = 0;
    ImGuiID counter = 0;
    bool dirty = true;
    ImVector<ImWchar> iconRanges;

    std::vector<std::string> configNames;
    int configSelected = -1;
    std::string configName;
    bool autoLoad = false;
    std::vector<std::string> themeNames;
    int themeSelected = -1;
    std::string themeName;

    Popup popups[2];
    int layer = -1;
    bool blocked = false;
    WheelTarget wheel;

    Element* listening = nullptr;
    bool bound = false;
    Element* confirming = nullptr;
    float confirmUntil = 0.0f;
    ImGuiID activeSlider = 0;

    Element* tooltipOwner = nullptr;
    Element* tooltipCandidate = nullptr;
    std::string tooltipText;
    float tooltipSince = 0.0f;
    ImVec2 tooltipAnchor;
    Color* pickerTarget = nullptr;
    float pickerHue = 0.0f;

    enum class Modal { None, Search, Dialog } modal = Modal::None;
    bool modalOpen = false;
    bool modalFocus = false;
    Dialog dialog;
    std::string query;
    std::string queryCached = "\n";
    std::vector<int> results;
    int resultIndex = 0;
    float resultScroll = 0.0f;
    float resultScrollTarget = 0.0f;
    Element* highlight = nullptr;
    float highlightSince = -100.0f;

    std::vector<Toast> toasts;

    bool dragging = false;
    ImVec2 dragPosition;
    bool resizing = false;
    ImVec2 resizeSize;
    ImVec2 hotkeyPosition{16.0f, 312.0f};
    Section* dragSection = nullptr;
    Page* dragPage = nullptr;
    ImVec2 dragOffset;
    ImRect dragRect;
    float reorderTime = -100.0f;
    bool placed = false;
    float visibility = 0.0f;
    float reveal = 0.0f;
    float gate = 0.0f;
    bool locked = false;
    bool verifying = false;
    bool gateFocus = false;
    bool greeted = false;
    float rejected = -100.0f;
    std::function<void(std::string_view)> verify;
    std::string licenseKey;
    std::string licenseMessage;
    std::mutex inboxMutex;
    Inbox inbox;
    float veil = 0.0f;
    float dock = 0.0f;
    bool staged = false;
    enum class Phase { Idle, Loading, Finishing } phase = Phase::Idle;
    std::function<void()> launch;
    float loadTarget = 0.0f;
    float loadShown = 0.0f;
    float failed = -100.0f;
    ImVec2 cardShift;
    ImVec2 cardDrag;
    bool cardDragging = false;
    std::string activity;
    std::string loadError;
    float tabSwitch = -100.0f;
    int shownTab = 0;

    explicit State(Menu& owner) : menu(owner) {
        animations = multi("Animations", animationMask, {"Rainbow", "Fading"});
        animations.id = nextId();
    }

    ImGuiID nextId() { return ImHashData(&++counter, sizeof counter, 0x424C534D); }

    template <typename T>
    T& bind(std::string_view flag, T& variable) {
        if (!flag.empty())
            references.insert_or_assign(std::string(flag), Reference(&variable));
        return variable;
    }

    template <typename T>
    T& slot(std::string_view flag, T initial) {
        const auto found = references.find(std::string(flag));
        if (found != references.end())
            return *std::get<T*>(found->second);
        return bind(flag, std::get<T>(owned.emplace_back(std::move(initial))));
    }

    Element& add(std::deque<Element>& into, Element e, std::string_view flag = {}) {
        e.id = nextId();
        e.flag = flag;
        dirty = true;
        return into.emplace_back(std::move(e));
    }

    void touch(Element& e, const std::string& flag) {
        if (e.changed)
            e.changed();
        if (!flag.empty() && menu.onChange)
            menu.onChange(flag);
    }

    const char* logo() const { return menu.options.logo ? menu.options.logo : icon::logo; }

    const ImVec4& color(Slot slot) const { return palette[slot]; }

    ImU32 col(const ImVec4& c, float a = 1.0f) const {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * a * alpha));
    }

    ImU32 col(Slot slot, float a = 1.0f) const { return col(palette[slot], a); }

    ImVec2 px(const ImVec2& p) const {
        return ImVec2(ImFloor(p.x * scale + 0.5f), ImFloor(p.y * scale + 0.5f));
    }

    Easing easing() const { return static_cast<Easing>(ImClamp(menu.options.easingStyle, 0, static_cast<int>(easingNames.size()) - 1)); }

    float tween(ImGuiID id, float target, float duration = 0.0f) {
        int* slot = tweenIndex.GetIntRef(id, -1);
        if (*slot < 0) {
            *slot = tweens.Size;
            tweens.push_back(Tween{target, target, -1000.0f});
        }
        Tween& t = tweens[*slot];
        const float length = duration > 0.0f ? duration : ImMax(menu.options.tweenSpeed, 0.01f);
        const float value = t.from + (t.to - t.from) * ease(easing(), (time - t.start) / length);
        if (t.to != target) {
            t.from = value;
            t.to = target;
            t.start = time;
        }
        return value;
    }

    void settle(ImGuiID id, float value) {
        const int slot = tweenIndex.GetInt(id, -1);
        if (slot >= 0)
            tweens[slot] = Tween{value, value, -1000.0f};
    }

    float approach(float current, float target) const {
        return current + (target - current) * (1.0f - std::exp(-delta * 18.0f));
    }

    float advance(float progress, bool forward, float in, float out) const {
        return ImSaturate(progress + (forward ? delta / in : -delta / out));
    }

    float opacity(float progress) const {
        const float t = ImSaturate(progress * 2.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    bool sealed() const { return locked || staged; }

    float shake(float since) const {
        return since < 0.4f ? std::sin(since * 42.0f) * 7.0f * (1.0f - since / 0.4f) : 0.0f;
    }

    ImVec4 tone(Level level) const {
        switch (level) {
        case Level::Success: return ImVec4(0.47f, 0.86f, 0.60f, 1.0f);
        case Level::Warning: return color(Risky);
        case Level::Error: return color(Warning);
        default: return color(Unselected);
        }
    }

    void pop(const ImVec2& pivot, float progress) const {
        if (progress >= 1.0f)
            return;
        const float rest = (1.0f - progress) * (1.0f - progress) * (1.0f - progress);
        const float zoom = 1.0f - 0.035f * rest;
        const ImVec2 centre = pivot * scale;
        const ImVec2 shift(0.0f, rest * 10.0f * scale);
        for (ImDrawVert& vertex : draw->VtxBuffer)
            vertex.pos = centre + (vertex.pos - centre) * zoom + shift;
        for (ImDrawCmd& command : draw->CmdBuffer) {
            const ImVec2 min = centre + (ImVec2(command.ClipRect.x, command.ClipRect.y) - centre) * zoom + shift;
            const ImVec2 max = centre + (ImVec2(command.ClipRect.z, command.ClipRect.w) - centre) * zoom + shift;
            command.ClipRect = ImVec4(min.x, min.y, max.x, max.y);
        }
    }

    void fill(const ImRect& r, ImU32 c, float rounding = 0.0f, ImDrawFlags flags = 0) const {
        draw->AddRectFilled(px(r.Min), px(r.Max), c, rounding * scale, flags);
    }

    void gradient(const ImRect& r, const ImVec4& top, const ImVec4& bottom, float rounding, float a = 1.0f, ImDrawFlags flags = 0) const {
        const ImVec2 min = px(r.Min);
        const ImVec2 max = px(r.Max);
        const int start = draw->VtxBuffer.Size;
        draw->AddRectFilled(min, max, col(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), a), rounding * scale, flags);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(draw, start, draw->VtxBuffer.Size, min, ImVec2(min.x, max.y), col(top), col(bottom));
    }

    void scrim(const ImRect& r, const ImVec4& c, float rounding, ImDrawFlags flags) const {
        const ImVec2 min = px(r.Min);
        const ImVec2 max = px(r.Max);
        const int start = draw->VtxBuffer.Size;
        draw->AddRectFilled(min, max, col(c), rounding * scale, flags);
        for (int i = start; i < draw->VtxBuffer.Size; ++i) {
            ImDrawVert& vertex = draw->VtxBuffer[i];
            const float t = ImSaturate((vertex.pos.y - min.y) / (max.y - min.y));
            const ImU32 a = static_cast<ImU32>(static_cast<float>(vertex.col >> IM_COL32_A_SHIFT) * t);
            vertex.col = (vertex.col & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
        }
    }

    void stroke(const ImRect& r, ImU32 c, float rounding) const {
        const float thickness = ImMax(1.0f, ImFloor(scale + 0.5f));
        const ImVec2 nudge((thickness - 1.0f) * 0.5f, (thickness - 1.0f) * 0.5f);
        draw->AddRect(px(r.Min) + nudge, px(r.Max) - nudge, c, ImMax(rounding * scale - thickness * 0.5f, 0.0f), 0, thickness);
    }

    void shadow(const ImRect& r, float rounding, const ImVec4& tint = ImVec4(0.0f, 0.0f, 0.0f, 1.0f), float size = 6.0f, float strength = 0.07f) const {
        constexpr int layers = 6;
        for (int i = layers; i >= 1; --i) {
            const float e = size * static_cast<float>(i) / layers;
            fill(expanded(r, e, e), col(tint, strength / layers), rounding + e);
        }
    }

    float width(Font f, const char* begin, const char* end = nullptr) const {
        return fonts[f]->CalcTextSizeA(fontSizes[f] * scale, FLT_MAX, 0.0f, begin, end).x / scale;
    }

    void text(Font f, const ImVec2& p, ImU32 c, const char* begin, const char* end = nullptr) const {
        draw->AddText(fonts[f], fontSizes[f] * scale, px(p), c, begin, end);
    }

    void centered(Font f, const ImRect& r, ImU32 c, const char* s) const {
        text(f, ImVec2(r.Min.x + ImCeil((r.GetWidth() - width(f, s)) * 0.5f), r.Min.y + ImFloor((r.GetHeight() - fontSizes[f] - 1.0f) * 0.5f)), c, s);
    }

    float digits(Font f, ImVec2 p, ImU32 c, const char* s) const {
        const float digit = ImCeil(width(f, "0"));
        for (; *s; ++s) {
            const float glyph = width(f, s, s + 1);
            const float cell = *s >= '0' && *s <= '9' ? digit : ImCeil(glyph);
            text(f, ImVec2(p.x + ImFloor((cell - glyph) * 0.5f + 0.5f), p.y), c, s, s + 1);
            p.x += cell;
        }
        return p.x;
    }

    void pushClip(const ImRect& r) const { ImGui::PushClipRect(px(r.Min), px(r.Max), true); }
    void popClip() const { ImGui::PopClipRect(); }

    void fade(const ImRect& r, const ImVec4& c, bool top) const {
        const ImU32 solid = col(c);
        const ImU32 clear = col(c, 0.0f);
        draw->AddRectFilledMultiColor(px(r.Min), px(r.Max), top ? solid : clear, top ? solid : clear, top ? clear : solid, top ? clear : solid);
    }

    void edgeFade(const ImRect& view, const ImVec4& c, float amount, bool top, float overscan = 0.0f) {
        if (amount <= 0.0f)
            return;
        const float base = alpha;
        alpha = base * ImSaturate(amount);
        if (top) {
            fill(ImRect(view.Min.x, view.Min.y - overscan, view.Max.x, view.Min.y + 4.0f), col(c));
            fade(ImRect(view.Min.x, view.Min.y + 4.0f, view.Max.x, view.Min.y + 21.0f), c, true);
        } else {
            fade(ImRect(view.Min.x, view.Max.y - 20.0f, view.Max.x, view.Max.y - 4.0f), c, false);
            fill(ImRect(view.Min.x, view.Max.y - 4.0f, view.Max.x, view.Max.y + overscan), col(c));
        }
        alpha = base;
    }

    void fadeRight(const ImRect& r, const ImVec4& top, const ImVec4& bottom) const {
        draw->AddRectFilledMultiColor(px(r.Min), px(r.Max), col(top, 0.0f), col(top), col(bottom), col(bottom, 0.0f));
    }

    bool press(ImGuiID id, const ImRect& r, bool* hovered = nullptr, bool* held = nullptr) const {
        bool over = false;
        bool down = false;
        bool pressed = false;
        const ImRect bb(px(r.Min), px(r.Max));
        if (!blocked && ImGui::ItemAdd(bb, id))
            pressed = ImGui::ButtonBehavior(bb, id, &over, &down);
        if (hovered) *hovered = over;
        if (held) *held = down;
        return pressed;
    }

    bool contains(const ImRect& r) const { return !blocked && r.Contains(mouse); }

    void drag(bool& active, ImVec2& raw, ImVec2& position, const ImVec2& centred, bool grabbed) const {
        const ImGuiIO& io = ImGui::GetIO();
        if (grabbed) {
            active = true;
            raw = position;
        }
        if (active && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
            active = false;
        if (!active)
            return;
        raw += io.MouseDelta;
        position = raw;
        for (int axis = 0; axis < 2; ++axis) {
            if (std::fabs(raw[axis] - centred[axis]) >= 8.0f * scale)
                continue;
            const float middle = ImFloor(io.DisplaySize[axis] * 0.5f);
            position[axis] = centred[axis];
            ImGui::GetForegroundDrawList()->AddLine(axis ? ImVec2(0.0f, middle) : ImVec2(middle, 0.0f), axis ? ImVec2(io.DisplaySize.x, middle) : ImVec2(middle, io.DisplaySize.y), col(Text, 0.25f));
        }
    }

    void offerWheel(const ImRect& area, float* value, float limit, int depth) {
        if (limit > 0.0f && depth >= wheel.depth && contains(area))
            wheel = WheelTarget{value, limit, depth};
    }

    ImVec4 raised() const { return ImLerp(color(ElementFill), color(Text), 0.05f); }

    ImVec4 onAccent() const {
        const ImVec4& a = color(Accent);
        return a.x * 0.299f + a.y * 0.587f + a.z * 0.114f > 0.68f ? scaled(color(Background), 0.55f) : color(Text);
    }

    bool focused(ImGuiID id) const {
        ImGui::PushID(static_cast<int>(id));
        const bool active = ImGui::GetActiveID() == ImGui::GetID("##input");
        ImGui::PopID();
        return active;
    }

    void panel(const ImRect& r, const ImVec4& background, float rounding = 6.0f) const {
        draw->PushClipRectFullScreen();
        shadow(r, rounding, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 12.0f, 0.28f);
        draw->PopClipRect();
        fill(r, col(background), rounding);
        stroke(r, col(Outline), rounding);
    }

    void field(const ImRect& r, float glow = 0.0f, float rounding = 4.0f) const {
        const ImVec4 base = ImLerp(color(Field), color(Text), 0.05f * glow);
        shadow(r, rounding);
        gradient(r, base, shaded(base), rounding);
        stroke(r, col(Outline), rounding);
    }

    void resetPositions() {
        placed = false;
        menu.size = ImVec2(584.0f, 464.0f);
        hotkeyPosition = ImVec2(16.0f, 312.0f);
        for (Tab& tab : tabs)
            for (Page& page : tab.pages) {
                std::iota(page.order.begin(), page.order.end(), 0);
                for (Section& section : page.sections)
                    section.column = section.home;
            }
        reorderTime = time;
    }

    void openModal(Modal kind) {
        modal = kind;
        modalOpen = true;
        modalFocus = true;
        popups[0] = popups[1] = Popup{};
    }

    void openPopup(Popup::Type type, Element* owner, const ImRect& anchor, Color* target = nullptr) {
        const int level = ImMin(layer + 1, 1);
        Popup& p = popups[level];
        if (p.type == type && p.owner == owner && p.color == target && p.closed < 0.0f) {
            p.closed = time;
            return;
        }
        p = Popup{};
        p.type = type;
        p.owner = owner;
        p.color = target;
        p.anchor = anchor;
        p.opened = time;
        if (level == 0)
            popups[1] = Popup{};
    }

    void finalize();
    void settingsPage(Page& page);
    std::string serialize() const;
    void deserialize(std::string_view data);
    std::filesystem::path folder(const char* sub = "") const;
    bool writeFile(const std::filesystem::path& file, const std::string& data) const;
    std::string readFile(const std::filesystem::path& file) const;
    void refreshFiles();
    std::string themeText() const;
    void applyThemeText(std::string_view data);
    void begin();
    void updatePalette();
    void updateBinds();

    void beginLayer(const char* name, const ImRect& r, ImGuiWindowFlags flags, bool front);
    void endLayer();

    float elementHeight(const Element& e) const;
    void element(Element& e, const ImRect& r);
    void rowElement(Element& e, const ImRect& r);
    void sliderElement(Element& e, const ImRect& r);
    void dropdownElement(Element& e, const ImRect& r);
    void textboxElement(Element& e, const ImRect& r);
    void buttonElement(Element& e, const ImRect& r);
    void listElement(Element& e, const ImRect& r);
    float keyChip(Element& e, float right, float y);
    float valueChip(const char* value, float right, float y);
    void swatch(Element& e, int index, const ImRect& r);
    void knob(const ImVec2& center, const ImVec4& tint);
    bool input(ImGuiID id, const ImRect& box, std::string& value, const char* hint, float leftPad = 7.0f, bool focus = false);
    template <typename Elements>
    void stack(Elements& elements, const ImRect& area, float extra);
    template <typename Elements>
    float stackHeight(Elements& elements);
    float presence(Element& e);

    void window();
    void sidebar(const ImRect& area);
    void page(Tab& tab, const ImRect& area);
    void sectionHeader(Section& s, Page& page, const ImVec2& p, float width);
    void sectionBody(Section& s, const ImRect& box);
    void modalLayer(const ImRect& area);
    void searchModal(const ImRect& area, float t);
    void dialogModal(const ImRect& area, float t);
    void updateSearch();
    void popupLayers();
    ImRect popupRect(Popup& p);
    void popupBody(Popup& p, const ImRect& r);
    void dropdownPopup(Popup& p, const ImRect& r);
    void keybindPopup(Popup& p, const ImRect& r);
    void pickerPopup(Popup& p, const ImRect& r);
    void tooltipLayer();
    void floatingSection();
    void backdrop();
    void licenseGate();
    void loaderLayer();
    void loaderContent(const ImRect& area);
    bool railButton(ImGuiID id, const ImRect& pill, const char* glyph);
    void watermark();
    void hotkeys();
    void notifications();
};

void State::finalize() {
    dirty = false;
    entries.clear();
    binds.clear();
    for (int t = 0; t < static_cast<int>(tabs.size()); ++t) {
        Tab& tab = tabs[static_cast<size_t>(t)];
        for (int p = 0; p < static_cast<int>(tab.pages.size()); ++p) {
            Page& page = tab.pages[static_cast<size_t>(p)];
            for (int i = static_cast<int>(page.order.size()); i < static_cast<int>(page.sections.size()); ++i)
                page.order.push_back(i);
            for (Section& section : page.sections)
                for (Element& e : section.elements) {
                    if (e.key && !e.keyName.empty())
                        binds.push_back(&e);
                    if (e.label.empty() || e.kind == Kind::Divider)
                        continue;
                    const char* type = "Toggle";
                    switch (e.kind) {
                    case Kind::Row: type = e.key ? "Keybind" : e.toggle ? "Toggle" : "Colorpicker"; break;
                    case Kind::Slider: case Kind::Range: type = "Slider"; break;
                    case Kind::Dropdown: type = "Dropdown"; break;
                    case Kind::Textbox: type = "Textbox"; break;
                    case Kind::Button: type = "Button"; break;
                    case Kind::Label: type = "Label"; break;
                    case Kind::List: type = "List"; break;
                    case Kind::Divider: break;
                    }
                    entries.push_back(SearchEntry{&e, t, p, tab.name + " / " + section.title + " - " + type});
                }
        }
    }
    queryCached = "\n";
}

void State::settingsPage(Page& page) {
    Options& o = menu.options;
    auto section = [&](const char* title, int column) -> Section& {
        Section& s = page.sections.emplace_back();
        s.title = title;
        s.column = s.home = column;
        s.fill = 1.0f;
        s.id = nextId();
        return s;
    };
    auto chosen = [](const std::vector<std::string>& names, int index, const std::string& typed) {
        return !typed.empty() ? typed : index >= 0 && index < static_cast<int>(names.size()) ? names[static_cast<size_t>(index)] : std::string();
    };

    Section& configs = section("Configs", 0);
    add(configs.elements, list("", configNames, configSelected)).fill();
    add(configs.elements, textbox("", configName, "Config name..."));
    add(configs.elements, button("Save", [this, chosen] {
        const std::string name = chosen(configNames, configSelected, configName);
        if (!name.empty() && menu.saveConfig(name))
            menu.notify("Config saved", name);
    })).join();
    add(configs.elements, button("Load", [this, chosen] {
        const std::string name = chosen(configNames, configSelected, {});
        if (!name.empty() && menu.loadConfig(name))
            menu.notify("Config loaded", name);
    }));
    add(configs.elements, button("Delete", [this, chosen] {
        const std::string name = chosen(configNames, configSelected, {});
        std::error_code error;
        if (!name.empty() && std::filesystem::remove(folder() / (name + ".cfg"), error))
            configSelected = -1;
        refreshFiles();
    })).join();
    add(configs.elements, button("Refresh", [this] { refreshFiles(); }));
    add(configs.elements, toggle("Auto Load Config", autoLoad)).notify([this, chosen] {
        std::error_code error;
        const std::string name = chosen(configNames, configSelected, configName);
        if (autoLoad && !name.empty())
            writeFile(folder() / "autoload", name);
        else
            std::filesystem::remove(folder() / "autoload", error);
    });

    Section& general = section("Menu", 1);
    add(general.elements, row("Menu Bind")).bind(o.menuKey, {});
    add(general.elements, toggle("Keybind List", o.keybindList));
    add(general.elements, toggle("Hide Disabled Keybinds", o.hideDisabledKeybinds)).when(o.keybindList);
    add(general.elements, toggle("Watermark", o.watermark));
    add(general.elements, toggle("Optimised Dragging", o.optimisedDragging)).tip("Resizes the menu once you let go");
    add(general.elements, dropdown("Notification Origin", o.notificationOrigin, {"Top Left", "Top Center", "Top Right", "Bottom Left", "Bottom Center", "Bottom Right"}));
    add(general.elements, dropdown("Easing Style", o.easingStyle, easingNames));
    add(general.elements, slider("Tweening Speed", o.tweenSpeed, 0.0f, 2.0f, "%.1fs", 0.1f));
    add(general.elements, button("Reset Positions", [this] { resetPositions(); }));
    add(general.elements, button("Unload", [this] {
        if (menu.onUnload)
            menu.onUnload();
    }));

    std::vector<std::string> presetNames;
    for (const Preset& preset : presets)
        presetNames.emplace_back(preset.name);
    Section& theming = section("Theming", 1);
    add(theming.elements, dropdown("Preset", o.preset, std::move(presetNames))).notify([this] { menu.applyPreset(menu.options.preset); });
    for (int i = 0; i < SlotCount; ++i)
        add(theming.elements, row(slotNames[i])).color(menu.theme.*themeSlots[i]);
    add(theming.elements, list("", themeNames, themeSelected));
    add(theming.elements, textbox("", themeName, "Theme name..."));
    add(theming.elements, button("Save", [this, chosen] {
        const std::string name = chosen(themeNames, themeSelected, themeName);
        if (!name.empty() && writeFile(folder("themes") / (name + ".theme"), themeText()))
            menu.notify("Theme saved", name);
        refreshFiles();
    })).join();
    add(theming.elements, button("Load", [this, chosen] {
        const std::string name = chosen(themeNames, themeSelected, {});
        const std::string data = name.empty() ? std::string() : readFile(folder("themes") / (name + ".theme"));
        if (!data.empty())
            applyThemeText(data);
    }));
    add(theming.elements, button("Delete", [this, chosen] {
        const std::string name = chosen(themeNames, themeSelected, {});
        std::error_code error;
        if (!name.empty() && std::filesystem::remove(folder("themes") / (name + ".theme"), error))
            themeSelected = -1;
        refreshFiles();
    })).join();
    add(theming.elements, button("Refresh", [this] { refreshFiles(); }));
}

std::string State::serialize() const {
    std::vector<const std::string*> names;
    for (const auto& entry : references)
        names.push_back(&entry.first);
    std::sort(names.begin(), names.end(), [](const std::string* a, const std::string* b) { return *a < *b; });
    std::string out;
    for (const std::string* name : names)
        out += *name + "=" + encode(references.at(*name)) + "\n";
    return out;
}

void State::deserialize(std::string_view data) {
    eachLine(data, [&](const std::string& name, const std::string& text) {
        const auto found = references.find(name);
        if (found != references.end())
            decode(found->second, text);
    });
}

std::filesystem::path State::folder(const char* sub) const {
    return std::filesystem::path(menu.options.configDirectory) / sub;
}

bool State::writeFile(const std::filesystem::path& file, const std::string& data) const {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << data;
    return out.good();
}

std::string State::readFile(const std::filesystem::path& file) const {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void State::refreshFiles() {
    const auto scan = [](const std::filesystem::path& directory, const char* extension, std::vector<std::string>& out) {
        out.clear();
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(directory, error))
            if (entry.path().extension() == extension)
                out.push_back(entry.path().stem().string());
        std::sort(out.begin(), out.end());
    };
    scan(folder(), ".cfg", configNames);
    scan(folder("themes"), ".theme", themeNames);
}

std::string State::themeText() const {
    std::string out;
    for (int i = 0; i < SlotCount; ++i)
        out += std::string(slotNames[i]) + "=" + encode(Reference(&(menu.theme.*themeSlots[i]))) + "\n";
    return out;
}

void State::applyThemeText(std::string_view data) {
    std::copy(std::begin(palette), std::end(palette), std::begin(paletteFrom));
    paletteStart = time;
    eachLine(data, [&](const std::string& name, const std::string& text) {
        for (int i = 0; i < SlotCount; ++i)
            if (name == slotNames[i])
                decode(Reference(&(menu.theme.*themeSlots[i])), text);
    });
}

void State::updatePalette() {
    ImVec4 target[SlotCount];
    for (int i = 0; i < SlotCount; ++i)
        target[i] = resolve(menu.theme.*themeSlots[i], time);
    const float k = paletteReady ? ease(easing(), (time - paletteStart) / ImMax(menu.options.tweenSpeed, 0.01f)) : 1.0f;
    for (int i = 0; i < SlotCount; ++i)
        palette[i] = ImLerp(paletteFrom[i], target[i], k);
    paletteReady = true;
}

void State::updateBinds() {
    if (sealed())
        return;
    ImGuiIO& io = ImGui::GetIO();
    if (listening) {
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k) {
            const ImGuiKey key = static_cast<ImGuiKey>(k);
            if (key == ImGuiKey_MouseLeft || key == ImGuiKey_MouseWheelX || key == ImGuiKey_MouseWheelY || !ImGui::IsKeyPressed(key, false))
                continue;
            listening->key->key = key == ImGuiKey_Escape ? ImGuiKey_None : key;
            touch(*listening, listening->keyFlag);
            listening = nullptr;
            bound = true;
            return;
        }
        return;
    }
    if (io.WantTextInput)
        return;
    const Keybind& menuKey = menu.options.menuKey;
    if (menuKey.key != ImGuiKey_None && ImGui::IsKeyPressed(menuKey.key, false))
        menu.open = !menu.open;
    for (Element* e : binds) {
        if (!e->toggle || e->key->key == ImGuiKey_None)
            continue;
        const bool next = e->key->mode == Keybind::Mode::Hold ? ImGui::IsKeyDown(e->key->key) : *e->toggle != ImGui::IsKeyPressed(e->key->key, false);
        if (next != *e->toggle) {
            *e->toggle = next;
            touch(*e, e->flag);
        }
    }
}

void State::begin() {
    ImGuiIO& io = ImGui::GetIO();
    delta = io.DeltaTime;
    time += delta;
    mouse = io.MousePos / scale;
    alpha = 1.0f;
    layer = -1;
    blocked = false;
    wheel = WheelTarget{};
    tooltipCandidate = nullptr;
    bound = false;
    if (dirty)
        finalize();
    updatePalette();
    updateBinds();
    if (confirming && time > confirmUntil)
        confirming = nullptr;
    if (menu.selectedTab != shownTab) {
        shownTab = menu.selectedTab = ImClamp(menu.selectedTab, 0, ImMax(static_cast<int>(tabs.size()) - 1, 0));
        tabSwitch = time;
    }
    Inbox received;
    {
        std::lock_guard<std::mutex> guard(inboxMutex);
        std::swap(received, inbox);
    }
    if (received.verdict == 1) {
        locked = false;
        verifying = false;
    } else if (received.verdict == 2) {
        verifying = false;
        licenseMessage = std::move(received.verdictMessage);
        rejected = time;
        gateFocus = true;
    }
    if (received.progress >= 0.0f)
        loadTarget = received.progress;
    if (!received.activity.empty())
        activity = std::move(received.activity);
    if (received.outcome == 1) {
        phase = Phase::Finishing;
        loadTarget = 1.0f;
    } else if (received.outcome == 2) {
        phase = Phase::Idle;
        loadError = std::move(received.outcomeMessage);
        failed = time;
    }
    loadShown += (loadTarget - loadShown) * (1.0f - std::exp(-delta * 9.0f));
    if (phase == Phase::Finishing && loadShown > 0.995f) {
        phase = Phase::Idle;
        staged = false;
    }
    if (!sealed() && !greeted) {
        greeted = true;
        menu.notify(menu.options.title + " loaded", std::string("Press ") + keyLabel(menu.options.menuKey.key) + " to toggle the menu");
    }
    gate = advance(gate, locked, 0.26f, 0.18f);
    dock = advance(dock, staged && !locked && gate <= 0.0f, 0.3f, 0.2f);
    veil = advance(veil, sealed(), 0.22f, 0.3f);
    reveal = advance(reveal, menu.open && !sealed() && gate <= 0.0f && dock <= 0.0f, 0.26f, 0.17f);
    visibility = opacity(reveal);
    if (!menu.open || sealed())
        for (Popup& p : popups)
            if (p.type != Popup::Type::None && p.closed < 0.0f)
                p.closed = time;
}

void State::beginLayer(const char* name, const ImRect& r, ImGuiWindowFlags flags, bool front) {
    const ImVec2 min = px(r.Min);
    ImGui::SetNextWindowPos(min);
    ImGui::SetNextWindowSize(px(r.Max) - min);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    ImGui::Begin(name, nullptr, flags | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::PopStyleVar(3);
    if (front)
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    draw = ImGui::GetWindowDrawList();
}

void State::endLayer() {
    ImGui::End();
}

void State::knob(const ImVec2& center, const ImVec4& tint) {
    const ImVec2 c = center * scale;
    draw->AddCircleFilled(c + ImVec2(0.0f, scale), 5.5f * scale, col(ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 0.16f), 24);
    draw->AddCircleFilled(c, 5.0f * scale, col(tint), 24);
}

float State::valueChip(const char* value, float right, float y) {
    const float w = ImFloor(width(Small, value) + 0.5f) + 11.0f;
    const ImRect box(right - w, y, right, y + 17.0f);
    shadow(box, 4.0f, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 5.0f, 0.05f);
    gradient(box, color(Background), shaded(color(Background)), 4.0f);
    stroke(box, col(Outline), 4.0f);
    text(Small, ImVec2(box.Min.x + 6.0f, box.Min.y + 3.0f), col(ValueText), value);
    return w;
}

float State::keyChip(Element& e, float right, float y) {
    const char* name = listening == &e ? "..." : keyLabel(e.key->key);
    const float w = ImFloor(width(Small, name) + 0.5f) + 11.0f;
    const ImRect box(right - w, y, right, y + rowHeight);
    bool hovered = false;
    const ImGuiID id = child(e.id, 1);
    if (press(id, box, &hovered))
        listening = listening == &e ? nullptr : &e;
    if (hovered && !bound && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        openPopup(Popup::Type::Keybind, &e, box);
    const float glow = tween(child(e.id, 2), hovered || listening == &e ? 1.0f : 0.0f, 0.15f);
    shadow(box, 4.0f, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 5.0f, 0.05f);
    const ImVec4 base = ImLerp(color(Background), color(Text), 0.06f * glow);
    gradient(box, base, shaded(base), 4.0f);
    stroke(box, col(Outline), 4.0f);
    text(Small, ImVec2(box.Min.x + 5.0f, box.Min.y + 3.0f), col(ImLerp(color(ValueText), color(Text), glow)), name);
    return w;
}

void State::swatch(Element& e, int index, const ImRect& r) {
    Color& c = *e.colors[static_cast<size_t>(index)];
    if (press(child(e.id, 10 + index), r))
        openPopup(Popup::Type::Picker, &e, r, &c);
    const ImVec4 value = resolve(c, time);
    shadow(r, 4.0f, ImVec4(value.x * 0.5f, value.y * 0.5f, value.z * 0.5f, 1.0f), 3.0f, 0.10f);
    if (value.w < 0.995f) {
        fill(r, col(ImVec4(0.80f, 0.80f, 0.82f, 1.0f)), 4.0f);
        pushClip(ImRect(r.Min + ImVec2(1.0f, 1.0f), r.Max - ImVec2(1.0f, 1.0f)));
        for (int y = 0; y < 4; ++y)
            for (int x = y % 2; x < 4; x += 2)
                fill(ImRect(r.Min.x + 1.0f + x * 3.0f, r.Min.y + 1.0f + y * 3.0f, r.Min.x + 4.0f + x * 3.0f, r.Min.y + 4.0f + y * 3.0f), col(ImVec4(0.55f, 0.55f, 0.58f, 1.0f)));
        popClip();
    }
    fill(r, col(value), 4.0f);
    stroke(r, col(Outline, 0.85f), 4.0f);
}

void State::rowElement(Element& e, const ImRect& r) {
    float right = r.Max.x;
    const bool on = !e.toggle || *e.toggle;
    const float t = tween(e.id, on ? 1.0f : 0.0f);
    ImRect box;
    if (e.toggle) {
        box = ImRect(right - 28.0f, r.Min.y, right, r.Min.y + rowHeight);
        right -= 36.0f;
    }
    for (int i = static_cast<int>(e.colors.size()) - 1; i >= 0; --i) {
        swatch(e, i, ImRect(right - 14.0f, r.Min.y + 1.0f, right, r.Min.y + 15.0f));
        right -= 22.0f;
    }
    if (!e.popup.empty()) {
        const ImRect gear(right - 16.0f, r.Min.y, right, r.Min.y + rowHeight);
        bool hovered = false;
        if (press(child(e.id, 3), gear, &hovered))
            openPopup(Popup::Type::Panel, &e, gear);
        const float glow = tween(child(e.id, 4), hovered ? 1.0f : 0.0f, 0.15f);
        text(IconMedium, gear.Min, col(ImLerp(color(Unselected), color(Text), glow)), icon::cog);
        right -= 24.0f;
    }
    if (e.key)
        right -= keyChip(e, right, r.Min.y) + 8.0f;
    bool hovered = false;
    if (e.toggle && press(e.id, r, &hovered)) {
        *e.toggle = !*e.toggle;
        touch(e, e.flag);
    }
    if (hovered && !e.tooltip.empty())
        tooltipCandidate = &e;
    pushClip(ImRect(r.Min.x, r.Min.y - 2.0f, right + 2.0f, r.Max.y + 2.0f));
    text(Body, ImVec2(r.Min.x, r.Min.y + 1.0f), col(ImLerp(color(Unselected), color(Text), t)), e.label.c_str());
    popClip();
    if (!e.toggle)
        return;
    shadow(box, 8.0f, ImLerp(ImVec4(0.0f, 0.0f, 0.0f, 1.0f), scaled(color(Accent), 0.5f), t), 5.0f, 0.07f);
    gradient(box, scaled(color(Field), 0.93f), scaled(color(Field), 0.64f), 8.0f);
    gradient(box, lit(color(Accent)), dimmed(color(Accent)), 8.0f, t);
    stroke(box, col(Outline), 8.0f);
    knob(ImVec2(ImLerp(box.Min.x + 7.0f, box.Max.x - 8.0f, t), box.Min.y + 8.0f), ImLerp(color(ValueText), color(Text), t));
}

void State::sliderElement(Element& e, const ImRect& r) {
    const bool dual = e.kind == Kind::Range;
    char low[32];
    char high[32];
    std::snprintf(low, sizeof low, e.format.c_str(), dual ? e.range->low : *e.value);
    float right = r.Max.x;
    const float chipTop = r.Min.y - (dual ? 0.0f : 1.0f);
    if (dual) {
        std::snprintf(high, sizeof high, e.format.c_str(), e.range->high);
        right -= valueChip(high, right, chipTop) + 4.0f;
    }
    valueChip(low, right, chipTop);
    text(Body, ImVec2(r.Min.x, r.Min.y + (dual ? 1.0f : 0.0f)), col(Text), e.label.c_str());

    const float top = r.Min.y + (dual ? 25.0f : 22.0f);
    const ImRect track(r.Min.x, top, r.Max.x, top + 10.0f);
    const float span = track.GetWidth() - 10.0f;
    const float origin = track.Min.x + 4.0f;
    auto fraction = [&](float v) { return ImSaturate((v - e.min) / (e.max - e.min)); };
    auto snapped = [&](float f) { return ImClamp(e.min + ImFloor(f * (e.max - e.min) / e.step + 0.5f) * e.step, e.min, e.max); };

    const float before[2] = {dual ? e.range->low : *e.value, dual ? e.range->high : 0.0f};
    bool hovered = false;
    bool held = false;
    press(e.id, expanded(track, 0.0f, 4.0f), &hovered, &held);
    if (held) {
        const float f = ImSaturate((mouse.x - origin) / span);
        if (!dual) {
            *e.value = snapped(f);
        } else {
            if (activeSlider != e.id)
                activeSlider = std::fabs(f - fraction(e.range->low)) <= std::fabs(f - fraction(e.range->high)) ? e.id : child(e.id, 1);
            if (activeSlider == e.id)
                e.range->low = ImMin(snapped(f), e.range->high);
            else
                e.range->high = ImMax(snapped(f), e.range->low);
        }
    } else if (activeSlider == e.id || activeSlider == child(e.id, 1)) {
        activeSlider = 0;
    }

    if (before[0] != (dual ? e.range->low : *e.value) || (dual && before[1] != e.range->high))
        touch(e, e.flag);

    const float from = dual ? ImFloor(origin + span * tween(child(e.id, 2), fraction(e.range->low), 0.12f) + 0.5f) : track.Min.x;
    const float to = ImFloor(origin + span * tween(child(e.id, 3), fraction(dual ? e.range->high : *e.value), 0.12f) + 0.5f);
    shadow(track, 5.0f);
    gradient(track, scaled(color(Field), 0.90f), scaled(color(Field), 0.72f), 5.0f);
    if (to - from > 0.5f) {
        pushClip(ImRect(from, track.Min.y, to, track.Max.y));
        gradient(ImRect(dual ? from - 5.0f : track.Min.x, track.Min.y, ImMax(to + 5.0f, track.Min.x + 10.0f), track.Max.y), scaled(color(Accent), 0.95f), scaled(color(Accent), 0.78f), 5.0f);
        popClip();
    }
    stroke(track, col(Outline), 5.0f);
    if (dual)
        knob(ImVec2(from, track.Min.y + 5.0f), color(Text));
    knob(ImVec2(to, track.Min.y + 5.0f), color(Text));
}

void State::dropdownElement(Element& e, const ImRect& r) {
    float y = r.Min.y;
    if (!e.label.empty()) {
        text(Body, ImVec2(r.Min.x, y), col(Text), e.label.c_str());
        y += labelHeight;
    }
    const ImRect box(r.Min.x, y, r.Max.x, y + fieldHeight);
    bool hovered = false;
    if (press(e.id, box, &hovered))
        openPopup(Popup::Type::Dropdown, &e, box);
    const bool expandedList = (popups[0].owner == &e && popups[0].type == Popup::Type::Dropdown && popups[0].closed < 0.0f) || (popups[1].owner == &e && popups[1].closed < 0.0f);
    field(box, tween(child(e.id, 1), expandedList ? 1.0f : hovered ? 0.5f : 0.0f, 0.15f));

    char buffer[160] = "";
    const std::vector<std::string>& options = e.choices();
    if (e.mask) {
        size_t used = 0;
        for (size_t i = 0; i < options.size() && used + 1 < sizeof buffer; ++i)
            if (*e.mask & (1u << i))
                used += static_cast<size_t>(std::snprintf(buffer + used, sizeof buffer - used, used ? ", %s" : "%s", options[i].c_str()));
        if (!used)
            std::snprintf(buffer, sizeof buffer, "None");
    } else if (*e.index >= 0 && *e.index < static_cast<int>(options.size())) {
        std::snprintf(buffer, sizeof buffer, "%s", options[static_cast<size_t>(*e.index)].c_str());
    }
    pushClip(ImRect(box.Min.x + 1.0f, box.Min.y, box.Max.x - 26.0f, box.Max.y));
    text(Body, ImVec2(box.Min.x + 7.0f, box.Min.y + 5.0f), col(Unselected), buffer);
    popClip();
    if (width(Body, buffer) > box.GetWidth() - 33.0f)
        fadeRight(ImRect(box.Max.x - 44.0f, box.Min.y + 1.0f, box.Max.x - 26.0f, box.Max.y - 1.0f), color(Field), shaded(color(Field)));
    text(IconSmall, ImVec2(box.Max.x - 20.0f, box.Min.y + 6.0f), col(Unselected), icon::layout);
}

bool State::input(ImGuiID id, const ImRect& box, std::string& value, const char* hint, float leftPad, bool focus) {
    ImGui::PushID(static_cast<int>(id));
    ImGui::PushFont(fonts[Body]);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(leftPad * scale, 5.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, 0);
    ImGui::PushStyleColor(ImGuiCol_Text, col(Text));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, col(Unselected));
    ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, col(Accent, 0.35f));
    ImGui::SetCursorScreenPos(px(box.Min));
    ImGui::SetNextItemWidth((box.GetWidth() - 2.0f) * scale);
    if (focus)
        ImGui::SetKeyboardFocusHere();
    if (blocked)
        ImGui::BeginDisabled();
    const bool changed = ImGui::InputTextWithHint("##input", hint, value.data(), value.capacity() + 1, ImGuiInputTextFlags_CallbackResize, resizeString, &value);
    if (blocked)
        ImGui::EndDisabled();
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);
    ImGui::PopFont();
    ImGui::PopID();
    return changed;
}

void State::textboxElement(Element& e, const ImRect& r) {
    float y = r.Min.y;
    if (!e.label.empty()) {
        text(Body, ImVec2(r.Min.x, y), col(Text), e.label.c_str());
        y += labelHeight;
    }
    const ImRect box(r.Min.x, y, r.Max.x, y + fieldHeight);
    field(box, tween(child(e.id, 77), focused(e.id) ? 1.0f : 0.0f, 0.15f));
    if (input(e.id, box, *e.text, e.hint.c_str()))
        touch(e, e.flag);
}

void State::buttonElement(Element& e, const ImRect& r) {
    bool hovered = false;
    bool held = false;
    const bool armed = confirming == &e;
    if (press(e.id, r, &hovered, &held)) {
        if (e.style != ButtonStyle::Confirm || armed) {
            confirming = nullptr;
            if (e.action)
                e.action();
        } else {
            confirming = &e;
            confirmUntil = time + 2.0f;
        }
    }
    const float glow = tween(child(e.id, 1), held ? -0.6f : hovered ? 1.0f : 0.0f, 0.15f);
    const bool accent = e.style == ButtonStyle::Accent;
    const ImVec4 base = accent ? scaled(color(Accent), 0.98f + 0.06f * glow) : scaled(color(Field), 0.97f + 0.14f * glow);
    shadow(r, 4.0f, accent ? scaled(color(Accent), 0.5f) : ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 5.0f, accent ? 0.07f : 0.04f);
    gradient(r, base, shaded(base), 4.0f);
    stroke(r, col(Outline), 4.0f);
    char buffer[64];
    if (armed)
        std::snprintf(buffer, sizeof buffer, "Confirm? (%.1fs)", confirmUntil - time);
    centered(Body, r, col(accent ? onAccent() : color(Text)), armed ? buffer : e.label.c_str());
}

void State::listElement(Element& e, const ImRect& r) {
    float y = r.Min.y;
    if (!e.label.empty()) {
        text(Body, ImVec2(r.Min.x, y), col(Text), e.label.c_str());
        y += labelHeight;
    }
    const ImRect box(r.Min.x, y, r.Max.x, r.Max.y);
    shadow(box, 4.0f);
    fill(box, col(scaled(color(Sidebar), 0.98f)), 4.0f);
    const std::vector<std::string>& items = *e.items;
    const float overflow = static_cast<float>(items.size()) * itemHeight + 2.0f - box.GetHeight();
    offerWheel(box, &e.scrollTarget, overflow, 3);
    e.scrollTarget = ImClamp(e.scrollTarget, 0.0f, ImMax(overflow, 0.0f));
    e.scroll = approach(e.scroll, e.scrollTarget);
    pushClip(ImRect(box.Min + ImVec2(1.0f, 1.0f), box.Max - ImVec2(1.0f, 1.0f)));
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const ImRect item(box.Min.x + 1.0f, box.Min.y + 1.0f + i * itemHeight - e.scroll, box.Max.x - 1.0f, box.Min.y + 1.0f + (i + 1) * itemHeight - e.scroll);
        if (item.Max.y < box.Min.y || item.Min.y > box.Max.y)
            continue;
        bool hovered = false;
        if (press(child(e.id, 100 + i), item, &hovered)) {
            *e.index = i;
            touch(e, e.flag);
        }
        const float selected = tween(child(e.id, 5000 + i), *e.index == i ? 1.0f : 0.0f, 0.2f);
        const float glow = tween(child(e.id, 9000 + i), hovered ? 1.0f : 0.0f, 0.15f);
        fill(item, col(Text, 0.035f * glow + 0.03f * selected));
        fill(ImRect(item.Min.x + 7.0f, item.Min.y + 6.0f, item.Min.x + 9.0f, item.Max.y - 6.0f), col(Accent, selected), 1.0f);
        text(Body, ImVec2(item.Min.x + 8.0f + 8.0f * selected, item.Min.y + 5.0f), col(ImLerp(color(Unselected), color(Text), selected)), items[static_cast<size_t>(i)].c_str());
    }
    popClip();
    stroke(box, col(Outline), 4.0f);
}

float State::elementHeight(const Element& e) const {
    const float labelled = e.label.empty() ? 0.0f : labelHeight;
    switch (e.kind) {
    case Kind::Row: return rowHeight;
    case Kind::Slider: return e.joined ? 37.0f : 32.0f;
    case Kind::Range: return 35.0f;
    case Kind::Dropdown: case Kind::Textbox: return labelled + fieldHeight;
    case Kind::Button: return buttonHeight;
    case Kind::Label: return 31.0f;
    case Kind::Divider: return 15.0f;
    case Kind::List: return labelled + (e.stretch ? 3.0f : 1.0f) * itemHeight + 2.0f;
    }
    return rowHeight;
}

void State::element(Element& e, const ImRect& r) {
    if (highlight == &e) {
        const float glow = 1.0f - ImSaturate((time - highlightSince - 0.6f) / 0.8f);
        fill(expanded(r, 5.0f, 3.0f), col(Accent, 0.16f * glow), 4.0f);
        if (glow <= 0.0f)
            highlight = nullptr;
    }
    switch (e.kind) {
    case Kind::Row: rowElement(e, r); break;
    case Kind::Slider: case Kind::Range: sliderElement(e, r); break;
    case Kind::Dropdown: dropdownElement(e, r); break;
    case Kind::Textbox: textboxElement(e, r); break;
    case Kind::Button: buttonElement(e, r); break;
    case Kind::List: listElement(e, r); break;
    case Kind::Label:
        text(Body, ImVec2(r.Min.x, r.Min.y + 1.0f), col(Text), e.label.c_str());
        text(Caption, ImVec2(r.Min.x, r.Min.y + 18.0f), col(Subtitle), e.hint.c_str());
        break;
    case Kind::Divider: {
        float left = r.Min.x;
        if (!e.label.empty()) {
            text(Caption, ImVec2(left, r.Min.y), col(Inactive), e.label.c_str());
            left += ImFloor(width(Caption, e.label.c_str())) + 9.0f;
        }
        const ImRect bar(left, r.Min.y + 4.0f, r.Max.x, r.Min.y + 12.0f);
        const float outlined = color(Outline).w;
        const float base = alpha;
        alpha = base * outlined;
        shadow(bar, 4.0f, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 5.0f, 0.10f);
        fill(bar, col(Divider), 4.0f);
        alpha = base;
        stroke(bar, col(Outline), 4.0f);
        fill(ImRect(left, r.Min.y + 7.0f, r.Max.x, r.Min.y + 8.0f), col(Unselected, 0.22f * (1.0f - outlined)));
        break;
    }
    }
}

float State::presence(Element& e) {
    return e.dependency ? tween(child(e.id, 90), *e.dependency ? 1.0f : 0.0f) : 1.0f;
}

template <typename Elements>
float State::stackHeight(Elements& elements) {
    float total = 0.0f;
    for (size_t i = 0; i < elements.size(); ++i) {
        Element& e = elements[i];
        total += (elementHeight(e) + gap) * presence(e);
        if (e.joined)
            ++i;
    }
    return ImMax(total - gap, 0.0f);
}

template <typename Elements>
void State::stack(Elements& elements, const ImRect& area, float extra) {
    float y = area.Min.y;
    const float base = alpha;
    for (size_t i = 0; i < elements.size(); ++i) {
        Element& e = elements[i];
        const float shown = presence(e);
        const float height = elementHeight(e) + (e.stretch ? extra : 0.0f);
        if (shown > 0.01f && y < area.Max.y + 400.0f && y + height > area.Min.y - 400.0f) {
            alpha = base * shown;
            if (shown < 1.0f)
                pushClip(ImRect(area.Min.x - 6.0f, y - 2.0f, area.Max.x + 6.0f, y + height * shown + 2.0f));
            if (e.joined && i + 1 < elements.size()) {
                const float first = ImFloor((area.GetWidth() - 8.0f) * 0.5f + 0.5f);
                element(e, ImRect(area.Min.x, y, area.Min.x + first, y + height));
                element(elements[i + 1], ImRect(area.Min.x + first + 8.0f, y, area.Max.x, y + height));
            } else {
                element(e, ImRect(area.Min.x, y, area.Max.x, y + height));
            }
            if (shown < 1.0f)
                popClip();
        }
        y += (height + gap) * shown;
        if (e.joined)
            ++i;
    }
    alpha = base;
}

void State::sectionBody(Section& s, const ImRect& box) {
    shadow(box, 6.0f, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 8.0f, 0.05f);
    fill(box, col(ElementFill), 6.0f);
    const ImRect inner(box.Min.x + inset, box.Min.y + inset, box.Max.x - inset, box.Max.y - inset);
    const float content = stackHeight(s.elements);
    float extra = 0.0f;
    for (const Element& e : s.elements)
        if (e.stretch)
            extra = ImMax(inner.GetHeight() - content, 0.0f);
    const float overflow = content + extra - inner.GetHeight();
    offerWheel(box, &s.scrollTarget, overflow, 2);
    s.scrollTarget = ImClamp(s.scrollTarget, 0.0f, ImMax(overflow, 0.0f));
    s.scroll = approach(s.scroll, s.scrollTarget);
    pushClip(ImRect(box.Min + ImVec2(1.0f, 1.0f), box.Max - ImVec2(1.0f, 1.0f)));
    stack(s.elements, ImRect(inner.Min.x, inner.Min.y - s.scroll, inner.Max.x, inner.Max.y - s.scroll), extra);
    const ImRect view(box.Min + ImVec2(1.0f, 1.0f), box.Max - ImVec2(1.0f, 1.0f));
    edgeFade(view, color(ElementFill), s.scroll / 16.0f, true);
    edgeFade(view, color(ElementFill), (overflow - s.scroll) / 16.0f, false);
    popClip();
    stroke(box, col(SectionOutline), 6.0f);
}

void State::sectionHeader(Section& s, Page& page, const ImVec2& p, float width) {
    float x = p.x;
    if (!s.icon.empty()) {
        text(IconMedium, ImVec2(x, p.y - 1.0f), col(Unselected), s.icon.c_str());
        x += 26.0f;
    }
    text(Body, ImVec2(x, p.y), col(Unselected), s.title.c_str());
    if (!s.subtitle.empty())
        text(Caption, ImVec2(p.x, p.y + 20.0f), col(ValueText), s.subtitle.c_str());
    bool held = false;
    press(child(s.id, 1), ImRect(p.x, p.y - 4.0f, p.x + width, p.y + (s.subtitle.empty() ? 20.0f : 35.0f)), nullptr, &held);
    if (held && !dragSection && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 4.0f * scale)) {
        dragSection = &s;
        dragPage = &page;
        dragOffset = mouse - p;
    }
}

void State::page(Tab& tab, const ImRect& area) {
    Page& page = tab.pages[static_cast<size_t>(tab.page)];
    float top = area.Min.y + padding;
    if (tab.pages.size() > 1) {
        float x = area.Min.x + padding;
        for (int i = 0; i < static_cast<int>(tab.pages.size()); ++i) {
            const char* name = tab.pages[static_cast<size_t>(i)].name.c_str();
            const ImRect pill(x, top, x + ImFloor(width(Body, name) + 0.5f) + 22.0f, top + 26.0f);
            bool hovered = false;
            const ImGuiID id = ImHashStr(name, 0, ImHashStr(tab.name.c_str()));
            if (press(id, pill, &hovered) && tab.page != i) {
                tab.page = i;
                tabSwitch = time;
            }
            const float selected = tween(child(id, 1), tab.page == i ? 1.0f : 0.0f);
            const float base = alpha;
            alpha = base * selected;
            shadow(pill, 6.0f, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 6.0f, 0.03f);
            fill(pill, col(ElementFill), 6.0f);
            stroke(pill, col(Outline), 6.0f);
            alpha = base;
            centered(Body, pill, col(ImLerp(color(Unselected), color(Text), ImMax(selected, tween(child(id, 2), hovered ? 0.5f : 0.0f, 0.15f)))), name);
            x = pill.Max.x + 6.0f;
        }
        top += 36.0f;
    }

    const float inner = area.GetWidth() - padding * 3.0f;
    const float widths[2] = {ImFloor(inner * 0.5f + 0.5f), inner - ImFloor(inner * 0.5f + 0.5f)};
    const float lefts[2] = {area.Min.x + padding, area.Min.x + padding * 2.0f + widths[0]};
    const float available = area.Max.y - padding - top;
    const bool animate = time - reorderTime < menu.options.tweenSpeed + 0.1f || dragSection;

    if (dragSection && dragPage == &page) {
        const int column = mouse.x > lefts[1] - padding * 0.5f ? 1 : 0;
        dragSection->column = column;
        int dragged = 0;
        while (&page.sections[static_cast<size_t>(dragged)] != dragSection)
            ++dragged;
        page.order.erase(std::find(page.order.begin(), page.order.end(), dragged));
        float y = top - page.scroll[column];
        auto slot = page.order.begin();
        for (; slot != page.order.end(); ++slot) {
            Section& other = page.sections[static_cast<size_t>(*slot)];
            if (other.column != column)
                continue;
            const float height = (other.subtitle.empty() ? 25.0f : 41.0f) + stackHeight(other.elements) + inset * 2.0f;
            if (mouse.y - dragOffset.y < y + height * 0.5f)
                break;
            y += height + sectionGap;
        }
        page.order.insert(slot, dragged);
    }

    for (int c = 0; c < 2; ++c) {
        float fixed = 0.0f;
        float weights = 0.0f;
        int count = 0;
        for (int index : page.order) {
            Section& s = page.sections[static_cast<size_t>(index)];
            if (s.column != c)
                continue;
            fixed += (s.subtitle.empty() ? 25.0f : 41.0f) + (count++ ? sectionGap : 0.0f);
            if (s.fill > 0.0f)
                weights += s.fill;
            else
                fixed += stackHeight(s.elements) + inset * 2.0f;
        }
        const float overflow = weights > 0.0f ? 0.0f : fixed - available;
        const ImRect viewport(lefts[c] - padding * 0.5f, tab.pages.size() > 1 ? top - 4.0f : area.Min.y, lefts[c] + widths[c] + padding * 0.5f, area.Max.y - 6.0f);
        offerWheel(viewport, &page.scrollTarget[c], overflow, 1);
        page.scrollTarget[c] = ImClamp(page.scrollTarget[c], 0.0f, ImMax(overflow, 0.0f));
        page.scroll[c] = approach(page.scroll[c], page.scrollTarget[c]);

        pushClip(viewport);
        float y = top;
        for (int index : page.order) {
            Section& s = page.sections[static_cast<size_t>(index)];
            if (s.column != c)
                continue;
            const float header = s.subtitle.empty() ? 25.0f : 41.0f;
            const float body = s.fill > 0.0f ? ImMax(ImFloor((available - fixed) * s.fill / weights), 60.0f) : stackHeight(s.elements) + inset * 2.0f;
            const ImGuiID slot = child(s.id, 2);
            if (!animate)
                settle(slot, y);
            const float shown = tween(slot, y) - page.scroll[c];
            const ImRect box(lefts[c], shown + header, lefts[c] + widths[c], shown + header + body);
            if (&s == dragSection) {
                dragRect = ImRect(mouse - dragOffset, mouse - dragOffset + ImVec2(widths[c], header + body));
                fill(box, col(Text, 0.03f), 6.0f);
                stroke(box, col(SectionOutline, 0.6f), 6.0f);
            } else if (box.Max.y > viewport.Min.y - 40.0f && shown < viewport.Max.y + 40.0f) {
                sectionHeader(s, page, ImVec2(lefts[c], shown), widths[c]);
                sectionBody(s, box);
            }
            y += header + body + sectionGap;
        }
        const ImRect faded(viewport.Min.x, top, viewport.Max.x, area.Max.y - padding);
        edgeFade(faded, color(Background), page.scroll[c] / 16.0f, true, faded.Min.y - viewport.Min.y);
        edgeFade(faded, color(Background), (overflow - page.scroll[c]) / 16.0f, false, viewport.Max.y - faded.Max.y);
        popClip();
    }

    if (dragSection && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        const ImGuiID slot = child(dragSection->id, 2);
        const int index = tweenIndex.GetInt(slot, -1);
        if (index >= 0)
            tweens[index] = Tween{dragRect.Min.y + page.scroll[dragSection->column], tweens[index].to, time};
        dragSection = nullptr;
        dragPage = nullptr;
        reorderTime = time;
    }
}

void State::sidebar(const ImRect& area) {
    text(IconLarge, ImVec2(area.Min.x + 19.0f, area.Min.y + 14.0f), col(Accent), logo());
    text(Title, ImVec2(area.Min.x + 51.0f, area.Min.y + 14.0f), col(Text), menu.options.title.c_str());

    float y = area.Min.y + 49.0f;
    const std::string* category = nullptr;
    for (int i = 0; i < static_cast<int>(tabs.size()); ++i) {
        Tab& tab = tabs[static_cast<size_t>(i)];
        if (!category || tab.category != *category) {
            category = &tab.category;
            text(Small, ImVec2(area.Min.x + 10.0f, y + 1.0f), col(Unselected), category->c_str());
            y += 12.0f + gap;
        }
        const ImRect pill(area.Min.x + 9.0f, y, area.Max.x - 9.0f, y + 26.0f);
        const ImGuiID id = ImHashStr(tab.name.c_str(), 0, 0x54414253);
        bool hovered = false;
        if (press(id, pill, &hovered))
            menu.selectedTab = i;
        const float selected = tween(child(id, 1), menu.selectedTab == i ? 1.0f : 0.0f);
        const float glow = ImMax(selected, tween(child(id, 2), hovered ? 0.45f : 0.0f, 0.15f));
        const float base = alpha;
        alpha = base * selected;
        shadow(pill, 6.0f, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 6.0f, 0.03f);
        fill(pill, col(ElementFill), 6.0f);
        stroke(pill, col(Outline), 6.0f);
        alpha = base;
        const ImU32 tint = col(ImLerp(color(Unselected), color(Text), glow));
        text(IconMedium, ImVec2(pill.Min.x + 7.0f, pill.Min.y + 5.0f), tint, tab.icon.c_str());
        text(Body, ImVec2(pill.Min.x + 33.0f, pill.Min.y + 6.0f), tint, tab.name.c_str());
        y += 26.0f + gap;
    }

    const ImRect box(area.Min.x + 9.0f, area.Max.y - 37.0f, area.Max.x - 9.0f, area.Max.y - 9.0f);
    bool hovered = false;
    if (press(ImHashStr("search"), box, &hovered))
        openModal(Modal::Search);
    const float glow = tween(ImHashStr("search.hover"), hovered ? 1.0f : 0.0f, 0.15f);
    shadow(box, 6.0f, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 6.0f, 0.03f);
    fill(box, col(ImLerp(color(ElementFill), color(Text), 0.05f * glow)), 6.0f);
    stroke(box, col(Outline), 6.0f);
    text(IconMedium, ImVec2(box.Min.x + 7.0f, box.Min.y + 6.0f), col(Unselected), icon::magnify);
    text(Body, ImVec2(box.Min.x + 31.0f, box.Min.y + 7.0f), col(Unselected), "Search...");
}

void State::updateSearch() {
    if (query == queryCached)
        return;
    queryCached = query;
    results.clear();
    resultIndex = 0;
    resultScrollTarget = 0.0f;
    for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
        const SearchEntry& entry = entries[static_cast<size_t>(i)];
        if (query.empty() || ImStristr(entry.element->label.c_str(), nullptr, query.c_str(), nullptr) || ImStristr(entry.path.c_str(), nullptr, query.c_str(), nullptr))
            results.push_back(i);
    }
}

void State::searchModal(const ImRect& area, float t) {
    const ImVec2 extent(340.0f, 255.0f);
    const ImVec2 origin(ImFloor(area.GetCenter().x - extent.x * 0.5f), ImFloor(area.GetCenter().y - extent.y * 0.5f - 5.0f + (1.0f - t) * 10.0f));
    const ImRect box(origin, origin + extent);
    panel(box, raised(), 8.0f);
    updateSearch();

    text(Heading, ImVec2(box.Min.x + 11.0f, box.Min.y + 11.0f), col(Text), query.empty() ? "Search" : query.c_str());
    const ImRect escape(box.Max.x - 38.0f, box.Min.y + 11.0f, box.Max.x - 12.0f, box.Min.y + 27.0f);
    if (press(ImHashStr("search.escape"), escape))
        modalOpen = false;
    fill(escape, col(Text, 0.10f), 4.0f);
    text(Small, ImVec2(escape.Min.x + 4.0f, escape.Min.y + 3.0f), col(Text), "ESC");

    const ImRect bar(box.Min.x + 11.0f, box.Min.y + 37.0f, box.Max.x - 11.0f, box.Min.y + 65.0f);
    fill(bar, col(ElementFill), 6.0f);
    stroke(bar, col(Outline), 6.0f);
    text(IconMedium, ImVec2(bar.Min.x + 8.0f, bar.Min.y + 6.0f), col(Unselected), icon::magnify);
    input(0, ImRect(bar.Min.x, bar.Min.y + 2.0f, bar.Max.x, bar.Max.y), query, "Search for elements...", 31.0f, modalFocus);
    modalFocus = false;

    const int count = static_cast<int>(results.size());
    if (count && ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        resultIndex = (resultIndex + 1) % count;
    if (count && ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        resultIndex = (resultIndex + count - 1) % count;
    int chosen = count && ImGui::IsKeyPressed(ImGuiKey_Enter, false) ? resultIndex : -1;

    const ImRect listing(box.Min.x + 11.0f, box.Min.y + 75.0f, box.Max.x - 11.0f, box.Min.y + 207.0f);
    const float overflow = count * 46.0f - 6.0f - listing.GetHeight();
    offerWheel(listing, &resultScrollTarget, overflow, 5);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        resultScrollTarget = ImClamp(resultScrollTarget, (resultIndex + 1) * 46.0f - 6.0f - listing.GetHeight(), resultIndex * 46.0f);
    resultScrollTarget = ImClamp(resultScrollTarget, 0.0f, ImMax(overflow, 0.0f));
    resultScroll = approach(resultScroll, resultScrollTarget);
    pushClip(expanded(listing, 1.0f, 1.0f));
    for (int i = 0; i < count; ++i) {
        const float y = listing.Min.y + i * 46.0f - resultScroll;
        const ImRect card(listing.Min.x, y, listing.Max.x, y + 40.0f);
        if (card.Max.y < listing.Min.y || card.Min.y > listing.Max.y)
            continue;
        const SearchEntry& entry = entries[static_cast<size_t>(results[static_cast<size_t>(i)])];
        bool hovered = false;
        if (press(child(ImHashStr("search.result"), i), card, &hovered))
            chosen = i;
        if (hovered && (ImGui::GetIO().MouseDelta.x != 0.0f || ImGui::GetIO().MouseDelta.y != 0.0f))
            resultIndex = i;
        const float selected = tween(child(ImHashStr("search.selected"), i), resultIndex == i ? 1.0f : 0.0f, 0.15f);
        fill(card, col(ImLerp(color(ElementFill), scaled(color(ElementFill), 1.12f), selected)), 6.0f);
        stroke(card, col(Outline), 6.0f);
        fill(ImRect(card.Min.x, card.Min.y + 12.0f, card.Min.x + 2.0f, card.Max.y - 12.0f), col(Unselected, 0.4f + 0.6f * selected), 1.0f);
        text(Body, ImVec2(card.Min.x + 11.0f, card.Min.y + 5.0f), col(Text), entry.element->label.c_str());
        text(Caption, ImVec2(card.Min.x + 11.0f, card.Min.y + 21.0f), col(Unselected), entry.path.c_str());
    }
    popClip();

    fill(ImRect(box.Min.x + 11.0f, box.Max.y - 38.0f, box.Max.x - 11.0f, box.Max.y - 37.0f), col(Unselected, 0.3f));
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, count == 1 ? "%d result" : "%d results", count);
    text(Caption, ImVec2(box.Min.x + 11.0f, box.Max.y - 26.0f), col(Unselected), buffer);
    float x = box.Max.x - 11.0f - width(Caption, "open");
    text(Caption, ImVec2(x, box.Max.y - 26.0f), col(Unselected), "open");
    x -= 16.0f;
    text(IconSmall, ImVec2(x, box.Max.y - 24.0f), col(Unselected), icon::keyboardReturn);
    x -= 10.0f + width(Caption, "navigate");
    text(Caption, ImVec2(x, box.Max.y - 26.0f), col(Unselected), "navigate");
    text(IconSmall, ImVec2(x - 16.0f, box.Max.y - 24.0f), col(Unselected), icon::arrowDown);
    text(IconSmall, ImVec2(x - 27.0f, box.Max.y - 24.0f), col(Unselected), icon::arrowUp);

    if (chosen >= 0) {
        const SearchEntry& entry = entries[static_cast<size_t>(results[static_cast<size_t>(chosen)])];
        menu.selectedTab = entry.tab;
        tabs[static_cast<size_t>(entry.tab)].page = entry.page;
        highlight = entry.element;
        highlightSince = time;
        modalOpen = false;
    }
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !box.Contains(mouse) && ImGui::IsWindowHovered())
        modalOpen = false;
}

void State::dialogModal(const ImRect& area, float t) {
    const ImVec2 extent(270.0f, 104.0f);
    const ImVec2 origin(ImFloor(area.GetCenter().x - extent.x * 0.5f), ImFloor(area.GetCenter().y - extent.y * 0.5f + (1.0f - t) * 10.0f));
    const ImRect box(origin, origin + extent);
    panel(box, raised(), 8.0f);
    text(Body, ImVec2(box.Min.x + 13.0f, box.Min.y + 12.0f), col(Text), dialog.title.c_str());
    draw->AddText(fonts[Caption], fontSizes[Caption] * scale, px(ImVec2(box.Min.x + 13.0f, box.Min.y + 32.0f)), col(Unselected), dialog.body.c_str(), nullptr, (extent.x - 26.0f) * scale);

    const float half = ImFloor((extent.x - 26.0f - 8.0f) * 0.5f);
    const ImRect cancel(box.Min.x + 13.0f, box.Max.y - 38.0f, box.Min.x + 13.0f + half, box.Max.y - 12.0f);
    const ImRect confirm(cancel.Max.x + 8.0f, cancel.Min.y, box.Max.x - 13.0f, cancel.Max.y);
    bool hovered = false;
    if (press(ImHashStr("dialog.cancel"), cancel, &hovered))
        modalOpen = false;
    const ImVec4 base = scaled(color(Field), hovered ? 1.1f : 0.97f);
    gradient(cancel, base, shaded(base), 4.0f);
    stroke(cancel, col(Outline), 4.0f);
    centered(Body, cancel, col(Text), "Cancel");
    if (press(ImHashStr("dialog.confirm"), confirm, &hovered)) {
        modalOpen = false;
        if (dialog.confirm)
            dialog.confirm();
    }
    const ImVec4 accent = scaled(color(Accent), hovered ? 1.04f : 0.98f);
    gradient(confirm, accent, shaded(accent), 4.0f);
    centered(Body, confirm, col(onAccent()), "Confirm");
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !box.Contains(mouse) && ImGui::IsWindowHovered())
        modalOpen = false;
}

void State::modalLayer(const ImRect& area) {
    const float t = tween(ImHashStr("modal"), modalOpen ? 1.0f : 0.0f, 0.25f);
    if (t <= 0.004f) {
        if (!modalOpen)
            modal = Modal::None;
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        modalOpen = false;
    const float base = alpha;
    fill(area, col(ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 0.55f * t), 8.0f);
    alpha = base * t;
    blocked = !modalOpen;
    if (modal == Modal::Search)
        searchModal(area, t);
    else if (modal == Modal::Dialog)
        dialogModal(area, t);
    alpha = base;
}

void State::window() {
    ImGuiIO& io = ImGui::GetIO();
    if (!placed) {
        if (menu.position.x < 0.0f)
            menu.position = ImFloor((io.DisplaySize - menu.size * scale) * 0.5f);
        placed = true;
    }
    menu.size = ImMax(menu.size, minimumSize);
    const ImVec2 origin = menu.position / scale;
    const ImRect area(origin, origin + menu.size);

    alpha = visibility;
    beginLayer("##blossom", area, menu.open && !sealed() ? 0 : ImGuiWindowFlags_NoInputs, false);
    const bool hoveredWindow = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    blocked = modal != Modal::None || !menu.open || sealed();

    fill(area, col(Background), 8.0f);
    fill(ImRect(area.Min, ImVec2(area.Min.x + sidebarWidth, area.Max.y)), col(Sidebar), 8.0f, ImDrawFlags_RoundCornersLeft);
    fill(ImRect(area.Min.x + sidebarWidth, area.Min.y + 1.0f, area.Min.x + sidebarWidth + 1.0f, area.Max.y - 1.0f), col(Outline));

    sidebar(ImRect(area.Min.x + 1.0f, area.Min.y + 1.0f, area.Min.x + sidebarWidth, area.Max.y - 1.0f));
    const ImRect content(area.Min.x + sidebarWidth + 1.0f, area.Min.y + 1.0f, area.Max.x - 1.0f, area.Max.y - 1.0f);
    pushClip(content);
    const float base = alpha;
    alpha = base * ease(Easing::Quad, (time - tabSwitch) / 0.22f);
    if (!tabs.empty())
        page(tabs[static_cast<size_t>(shownTab)], content);
    alpha = base;
    popClip();
    stroke(area, col(Outline), 8.0f);

    const ImRect grip(area.Max - ImVec2(14.0f, 14.0f), area.Max);
    bool gripHeld = false;
    press(ImHashStr("grip"), grip, nullptr, &gripHeld);
    if (gripHeld) {
        if (!resizing)
            resizeSize = menu.size;
        resizing = true;
        resizeSize = ImMax(resizeSize + io.MouseDelta / scale, minimumSize);
        if (!menu.options.optimisedDragging)
            menu.size = resizeSize;
    } else if (resizing) {
        resizing = false;
        menu.size = resizeSize;
    }

    if (wheel.value && io.MouseWheel != 0.0f && hoveredWindow)
        *wheel.value = ImClamp(*wheel.value - io.MouseWheel * 48.0f, 0.0f, wheel.limit);

    drag(dragging, dragPosition, menu.position, ImFloor((io.DisplaySize - menu.size * scale) * 0.5f), !blocked && hoveredWindow && !ImGui::IsAnyItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !dragSection);

    modalLayer(area);
    alpha = 1.0f;
    blocked = false;
    pop(area.GetCenter(), reveal);
    endLayer();

    if (resizing && menu.options.optimisedDragging)
        ImGui::GetForegroundDrawList()->AddRect(px(origin), px(origin + resizeSize), col(Accent, 0.8f), 8.0f * scale);
}

void State::floatingSection() {
    if (!dragSection)
        return;
    alpha = 0.92f;
    layer = -1;
    beginLayer("##blossom.drag", expanded(dragRect, 12.0f, 12.0f), ImGuiWindowFlags_NoInputs, true);
    blocked = true;
    const float header = dragSection->subtitle.empty() ? 25.0f : 41.0f;
    sectionHeader(*dragSection, *dragPage, dragRect.Min, dragRect.GetWidth());
    sectionBody(*dragSection, ImRect(dragRect.Min.x, dragRect.Min.y + header, dragRect.Max.x, dragRect.Max.y));
    blocked = false;
    alpha = 1.0f;
    endLayer();
}

ImRect State::popupRect(Popup& p) {
    const ImRect& a = p.anchor;
    switch (p.type) {
    case Popup::Type::Dropdown: {
        const int visible = ImMin(static_cast<int>(p.owner->choices().size()), 7);
        const float search = p.owner->searchable ? fieldHeight + 5.0f : 0.0f;
        return ImRect(a.Min.x, a.Max.y + 5.0f, a.Max.x, a.Max.y + 5.0f + search + visible * itemHeight + 2.0f);
    }
    case Popup::Type::Keybind: return ImRect(a.Min.x, a.Max.y + 6.0f, a.Min.x + 202.0f, a.Max.y + 90.0f);
    case Popup::Type::Picker: return ImRect(a.Min.x, a.Max.y + 6.0f, a.Min.x + 215.0f, a.Max.y + 277.0f);
    case Popup::Type::Panel: return ImRect(a.Min.x, a.Max.y + 6.0f, a.Min.x + 204.0f, a.Max.y + 6.0f + stackHeight(p.owner->popup) + inset * 2.0f);
    case Popup::Type::None: break;
    }
    return ImRect();
}

void State::dropdownPopup(Popup& p, const ImRect& r) {
    Element& e = *p.owner;
    const std::vector<std::string>& options = e.choices();
    ImRect listing = r;
    if (e.searchable) {
        const ImRect bar(r.Min.x, r.Min.y, r.Max.x, r.Min.y + fieldHeight);
        panel(bar, raised(), 4.0f);
        text(IconMedium, ImVec2(bar.Min.x + 7.0f, bar.Min.y + 4.0f), col(Unselected), icon::magnify);
        input(child(e.id, 60), bar, p.query, "", 27.0f, time - p.opened < 0.05f);
        listing.Min.y += fieldHeight + 5.0f;
    }
    panel(listing, raised(), 4.0f);
    int shown = 0;
    for (const std::string& option : options)
        if (p.query.empty() || ImStristr(option.c_str(), nullptr, p.query.c_str(), nullptr))
            ++shown;
    const float overflow = shown * itemHeight + 2.0f - listing.GetHeight();
    p.scrollTarget = ImClamp(p.scrollTarget - (p.hovered ? ImGui::GetIO().MouseWheel * 48.0f : 0.0f), 0.0f, ImMax(overflow, 0.0f));
    p.scroll = approach(p.scroll, p.scrollTarget);
    pushClip(ImRect(listing.Min + ImVec2(1.0f, 1.0f), listing.Max - ImVec2(1.0f, 1.0f)));
    float y = listing.Min.y + 1.0f - p.scroll;
    for (int i = 0; i < static_cast<int>(options.size()); ++i) {
        const std::string& option = options[static_cast<size_t>(i)];
        if (!p.query.empty() && !ImStristr(option.c_str(), nullptr, p.query.c_str(), nullptr))
            continue;
        const ImRect item(listing.Min.x + 1.0f, y, listing.Max.x - 1.0f, y + itemHeight);
        y += itemHeight;
        if (item.Max.y < listing.Min.y || item.Min.y > listing.Max.y)
            continue;
        const bool on = e.mask ? (*e.mask >> i) & 1u : *e.index == i;
        bool hovered = false;
        if (press(child(e.id, 100 + i), item, &hovered)) {
            if (e.mask) {
                *e.mask ^= 1u << i;
            } else {
                *e.index = i;
                p.closed = time;
            }
            touch(e, e.flag);
        }
        const float selected = tween(child(e.id, 5000 + i), on ? 1.0f : 0.0f, 0.2f);
        const float glow = tween(child(e.id, 9000 + i), hovered ? 1.0f : 0.0f, 0.15f);
        fill(item, col(Text, 0.06f * glow + 0.05f * selected));
        fill(ImRect(item.Min.x + 7.0f, item.Min.y + 6.0f, item.Min.x + 9.0f, item.Max.y - 6.0f), col(Accent, selected), 1.0f);
        text(Body, ImVec2(item.Min.x + 8.0f + 10.0f * selected, item.Min.y + 5.0f), col(ImLerp(color(Unselected), color(Text), selected)), option.c_str());
    }
    popClip();
}

void State::keybindPopup(Popup& p, const ImRect& r) {
    Keybind& bind = *p.owner->key;
    panel(r, raised());
    const float half = 88.0f;
    const ImRect boxes[2] = {
        ImRect(r.Min.x + inset, r.Min.y + inset, r.Min.x + inset + half, r.Min.y + inset + buttonHeight),
        ImRect(r.Min.x + inset + half + 1.0f, r.Min.y + inset, r.Min.x + inset + half * 2.0f + 1.0f, r.Min.y + inset + buttonHeight)};
    const char* names[2] = {"On Toggle", "On Hold"};
    for (int i = 0; i < 2; ++i) {
        const Keybind::Mode mode = i ? Keybind::Mode::Hold : Keybind::Mode::Toggle;
        if (press(child(p.owner->id, 40 + i), boxes[i])) {
            bind.mode = mode;
            touch(*p.owner, p.owner->keyFlag);
        }
        const float selected = tween(child(p.owner->id, 42 + i), bind.mode == mode ? 1.0f : 0.0f, 0.2f);
        const ImVec4 accent = scaled(color(Accent), 0.98f);
        shadow(boxes[i], 4.0f, color(Accent), 5.0f, 0.12f * selected);
        gradient(boxes[i], accent, shaded(accent), 4.0f, selected);
        centered(Body, boxes[i], col(ImLerp(color(Text), onAccent(), selected)), names[i]);
    }
    const ImRect reset(r.Min.x + inset, r.Min.y + inset + buttonHeight + 10.0f, r.Max.x - inset, r.Max.y - inset);
    bool hovered = false;
    if (press(child(p.owner->id, 44), reset, &hovered)) {
        bind = p.owner->fallback;
        touch(*p.owner, p.owner->keyFlag);
    }
    const ImVec4 base = scaled(color(Field), hovered ? 1.1f : 0.97f);
    shadow(reset, 4.0f);
    gradient(reset, base, shaded(base), 4.0f);
    stroke(reset, col(Outline), 4.0f);
    const float w = width(Body, "Reset") + 22.0f;
    const float x = ImFloor(reset.GetCenter().x - w * 0.5f);
    text(IconMedium, ImVec2(x, reset.Min.y + 5.0f), col(Text), icon::refresh);
    text(Body, ImVec2(x + 22.0f, reset.Min.y + 6.0f), col(Text), "Reset");
}

void State::pickerPopup(Popup& p, const ImRect& r) {
    Color& target = *p.color;
    ImVec4& value = target.value;
    const Color before = target;
    panel(r, raised());
    float h, s, v;
    ImGui::ColorConvertRGBtoHSV(value.x, value.y, value.z, h, s, v);
    if (pickerTarget != &target) {
        pickerTarget = &target;
        pickerHue = h;
        animationMask = (target.rainbow ? 1u : 0u) | (target.fading ? 2u : 0u);
    }
    target.rainbow = animationMask & 1u;
    target.fading = animationMask & 2u;
    h = pickerHue;

    const ImRect square(r.Min.x + inset, r.Min.y + inset, r.Min.x + inset + 171.0f, r.Min.y + inset + 166.0f);
    const ImRect hueBar(square.Max.x + 10.0f, square.Min.y, r.Max.x - inset, square.Max.y);
    const ImRect alphaBar(square.Min.x, square.Max.y + 11.0f, r.Max.x - inset, square.Max.y + 22.0f);
    const ImGuiID id = ImHashStr("picker");
    bool held = false;

    press(child(id, 1), square, nullptr, &held);
    if (held) {
        s = ImSaturate((mouse.x - square.Min.x) / square.GetWidth());
        v = 1.0f - ImSaturate((mouse.y - square.Min.y) / square.GetHeight());
    }
    press(child(id, 2), expanded(hueBar, 3.0f, 0.0f), nullptr, &held);
    if (held)
        pickerHue = h = ImSaturate((mouse.y - hueBar.Min.y) / hueBar.GetHeight()) * 0.999f;
    press(child(id, 3), expanded(alphaBar, 0.0f, 3.0f), nullptr, &held);
    if (held)
        value.w = 1.0f - ImSaturate((mouse.x - alphaBar.Min.x) / alphaBar.GetWidth());
    ImGui::ColorConvertHSVtoRGB(h, s, v, value.x, value.y, value.z);

    ImVec4 pure(0.0f, 0.0f, 0.0f, 1.0f);
    ImGui::ColorConvertHSVtoRGB(h, 1.0f, 1.0f, pure.x, pure.y, pure.z);
    const ImU32 white = col(ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    const ImU32 black = col(ImVec4(0.0f, 0.0f, 0.0f, 1.0f));
    const ImU32 clear = col(ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 0.0f);
    draw->AddRectFilledMultiColor(px(square.Min), px(square.Max), white, col(pure), col(pure), white);
    draw->AddRectFilledMultiColor(px(square.Min), px(square.Max), clear, clear, black, black);
    stroke(square, col(Outline), 2.0f);

    for (int i = 0; i < 6; ++i) {
        ImVec4 a(0.0f, 0.0f, 0.0f, 1.0f);
        ImVec4 b(0.0f, 0.0f, 0.0f, 1.0f);
        ImGui::ColorConvertHSVtoRGB(i / 6.0f, 1.0f, 1.0f, a.x, a.y, a.z);
        ImGui::ColorConvertHSVtoRGB((i + 1) / 6.0f, 1.0f, 1.0f, b.x, b.y, b.z);
        const float y0 = hueBar.Min.y + hueBar.GetHeight() * i / 6.0f;
        const float y1 = hueBar.Min.y + hueBar.GetHeight() * (i + 1) / 6.0f;
        draw->AddRectFilledMultiColor(px(ImVec2(hueBar.Min.x, y0)), px(ImVec2(hueBar.Max.x, y1)), col(a), col(a), col(b), col(b));
    }
    stroke(hueBar, col(Outline), 2.0f);

    pushClip(alphaBar);
    fill(alphaBar, col(ImVec4(0.85f, 0.85f, 0.87f, 1.0f)));
    for (int x = 0; x * 4.0f < alphaBar.GetWidth(); ++x)
        for (int y = x % 2; y < 3; y += 2)
            fill(ImRect(alphaBar.Min.x + x * 4.0f, alphaBar.Min.y + y * 4.0f, alphaBar.Min.x + x * 4.0f + 4.0f, alphaBar.Min.y + y * 4.0f + 4.0f), col(ImVec4(0.62f, 0.62f, 0.65f, 1.0f)));
    popClip();
    const ImVec4 opaque(value.x, value.y, value.z, 1.0f);
    draw->AddRectFilledMultiColor(px(alphaBar.Min), px(alphaBar.Max), col(opaque), col(opaque, 0.0f), col(opaque, 0.0f), col(opaque));
    stroke(alphaBar, col(Outline), 5.0f);

    auto handle = [&](const ImVec2& centre, const ImVec4& tint) {
        draw->AddCircleFilled(centre * scale, 5.5f * scale, col(ImVec4(1.0f, 1.0f, 1.0f, 1.0f)), 24);
        draw->AddCircleFilled(centre * scale, 3.8f * scale, col(tint), 24);
    };
    handle(ImVec2(square.Min.x + s * square.GetWidth(), square.Min.y + (1.0f - v) * square.GetHeight()), opaque);
    handle(ImVec2(hueBar.GetCenter().x, hueBar.Min.y + h * hueBar.GetHeight()), pure);
    handle(ImVec2(alphaBar.Min.x + (1.0f - value.w) * alphaBar.GetWidth(), alphaBar.GetCenter().y), opaque);

    dropdownElement(animations, ImRect(r.Min.x + inset, alphaBar.Max.y + 14.0f, r.Max.x - inset, r.Max.y - inset));
    if (std::memcmp(&before.value, &value, sizeof value) != 0 || before.rainbow != target.rainbow || before.fading != target.fading)
        for (size_t i = 0; i < p.owner->colors.size(); ++i)
            if (p.owner->colors[i] == p.color)
                touch(*p.owner, i < p.owner->colorFlags.size() ? p.owner->colorFlags[i] : std::string());
}

void State::popupBody(Popup& p, const ImRect& r) {
    switch (p.type) {
    case Popup::Type::Dropdown: dropdownPopup(p, r); break;
    case Popup::Type::Keybind: keybindPopup(p, r); break;
    case Popup::Type::Picker: pickerPopup(p, r); break;
    case Popup::Type::Panel:
        panel(r, raised());
        stack(p.owner->popup, ImRect(r.Min.x + inset, r.Min.y + inset, r.Max.x - inset, r.Max.y - inset), 0.0f);
        break;
    case Popup::Type::None: break;
    }
}

void State::popupLayers() {
    const char* names[2] = {"##blossom.popup0", "##blossom.popup1"};
    const float length = 0.18f;
    for (int level = 0; level < 2; ++level) {
        Popup& p = popups[level];
        if (p.type == Popup::Type::None)
            continue;
        const float t = p.closed >= 0.0f ? 1.0f - (time - p.closed) / length : (time - p.opened) / length;
        if (p.closed >= 0.0f && t <= 0.0f) {
            p = Popup{};
            continue;
        }
        const float shown = ease(Easing::Quad, t);
        ImRect r = popupRect(p);
        r.Translate(ImVec2(0.0f, (shown - 1.0f) * 6.0f));
        alpha = shown * visibility;
        layer = level;
        beginLayer(names[level], r, p.closed >= 0.0f ? ImGuiWindowFlags_NoInputs : 0, true);
        p.hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        popupBody(p, r);
        endLayer();
    }
    layer = -1;
    alpha = 1.0f;
    if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        return;
    const bool inner = popups[1].type != Popup::Type::None && (popups[1].hovered || popups[1].opened == time);
    for (Popup& p : popups)
        if (p.type != Popup::Type::None && p.closed < 0.0f && p.opened != time && !p.hovered && !inner)
            p.closed = time;
    if (popups[0].closed >= 0.0f && popups[1].type != Popup::Type::None && popups[1].closed < 0.0f)
        popups[1].closed = time;
}

void State::tooltipLayer() {
    if (tooltipCandidate != tooltipOwner) {
        tooltipOwner = tooltipCandidate;
        tooltipSince = time;
    }
    const float t = tween(ImHashStr("tooltip"), tooltipOwner && time - tooltipSince > 0.35f ? 1.0f : 0.0f, 0.18f);
    if (tooltipOwner) {
        if (tooltipText != tooltipOwner->tooltip)
            tooltipText = tooltipOwner->tooltip;
        tooltipAnchor = mouse;
    }
    if (t <= 0.01f)
        return;
    const ImVec2 extent(ImFloor(width(Caption, tooltipText.c_str()) + 0.5f) + 22.0f, 28.0f);
    const ImRect box(tooltipAnchor + ImVec2(14.0f, 12.0f), tooltipAnchor + ImVec2(14.0f, 12.0f) + extent);
    alpha = t * visibility;
    beginLayer("##blossom.tooltip", box, ImGuiWindowFlags_NoInputs, true);
    panel(box, raised());
    centered(Caption, box, col(Unselected), tooltipText.c_str());
    endLayer();
    alpha = 1.0f;
}

void State::backdrop() {
    if (veil <= 0.0f)
        return;
    const float t = veil * veil * (3.0f - 2.0f * veil);
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0.0f, 0.0f), ImGui::GetIO().DisplaySize, col(ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 0.5f * t));
}

void State::licenseGate() {
    if (gate <= 0.0f)
        return;
    alpha = opacity(gate);
    const ImVec2 display = ImGui::GetIO().DisplaySize / scale;
    const ImVec2 extent(320.0f, 244.0f);
    const ImVec2 origin = ImFloor((display - extent) * 0.5f + cardShift / scale + ImVec2(shake(time - rejected), 0.0f));
    const ImRect box(origin, origin + extent);
    beginLayer("##blossom.license", box, locked ? 0 : ImGuiWindowFlags_NoInputs, true);
    const bool grabbed = locked && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    blocked = verifying || !locked;
    panel(box, color(Background), 10.0f);
    text(IconHero, ImVec2(box.GetCenter().x - 16.0f, box.Min.y + 24.0f), col(Accent), logo());
    centered(Title, ImRect(box.Min.x, box.Min.y + 64.0f, box.Max.x, box.Min.y + 86.0f), col(Text), menu.options.title.c_str());
    centered(Caption, ImRect(box.Min.x, box.Min.y + 90.0f, box.Max.x, box.Min.y + 105.0f), col(Unselected), "Enter your license key to continue");

    const ImGuiID id = ImHashStr("license.key");
    const ImRect entry(box.Min.x + 24.0f, box.Min.y + 122.0f, box.Max.x - 24.0f, box.Min.y + 152.0f);
    field(entry, tween(child(id, 77), focused(id) ? 1.0f : 0.0f, 0.15f), 6.0f);
    input(id, ImRect(entry.Min.x, entry.Min.y + 3.0f, entry.Max.x, entry.Max.y), licenseKey, "License key", 10.0f, gateFocus && locked);
    gateFocus = false;

    const ImRect submit(box.Min.x + 24.0f, box.Min.y + 162.0f, box.Max.x - 24.0f, box.Min.y + 192.0f);
    bool hovered = false;
    const bool pressed = press(ImHashStr("license.submit"), submit, &hovered) || ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    const float glow = tween(ImHashStr("license.hover"), verifying ? -1.0f : hovered ? 1.0f : 0.0f, 0.15f);
    const ImVec4 base = scaled(color(Accent), 0.98f + (glow < 0.0f ? 0.25f : 0.06f) * glow);
    gradient(submit, base, shaded(base), 6.0f);
    char caption[16] = "Continue";
    if (verifying)
        std::snprintf(caption, sizeof caption, "Verifying%.*s", 1 + static_cast<int>(time * 3.0f) % 3, "...");
    centered(Body, submit, col(onAccent()), caption);
    centered(Caption, ImRect(box.Min.x, box.Min.y + 204.0f, box.Max.x, box.Min.y + 219.0f), col(Warning), licenseMessage.c_str());
    if (pressed && !blocked && !licenseKey.empty()) {
        verifying = true;
        licenseMessage.clear();
        if (verify)
            verify(licenseKey);
    }
    const bool moving = cardDragging;
    drag(cardDragging, cardDrag, cardShift, ImVec2(0.0f, 0.0f), grabbed && !ImGui::IsAnyItemHovered());
    if (moving && !cardDragging)
        gateFocus = true;
    blocked = false;
    pop(box.GetCenter(), gate);
    endLayer();
    alpha = 1.0f;
}

bool State::railButton(ImGuiID id, const ImRect& pill, const char* glyph) {
    bool hovered = false;
    const bool pressed = press(id, pill, &hovered);
    const float glow = tween(child(id, 1), hovered ? 1.0f : 0.0f, 0.15f);
    fill(pill, col(Text, 0.06f * glow), 8.0f);
    text(IconBadge, ImVec2(pill.Min.x + 9.0f, pill.Min.y + 9.0f), col(ImLerp(color(Unselected), color(Text), glow)), glyph);
    return pressed;
}

void State::loaderContent(const ImRect& area) {
    const Loader& info = menu.loader;
    const ImRect art(area.Max.x - 203.0f, area.Min.y, area.Max.x, area.Max.y);
    const float right = art.Min.x - 20.0f;

    shadow(art, 10.0f, ImVec4(0.0f, 0.0f, 0.0f, 1.0f), 10.0f, 0.14f);
    if (info.art) {
        const float ratio = info.artSize.x / ImMax(info.artSize.y, 1.0f) * art.GetHeight() / art.GetWidth();
        const ImVec2 crop(ratio > 1.0f ? 0.5f - 0.5f / ratio : 0.0f, ratio > 1.0f ? 0.0f : 0.5f - 0.5f * ratio);
        draw->AddImageRounded(info.art, px(art.Min), px(art.Max), crop, ImVec2(1.0f, 1.0f) - crop, col(ImVec4(1.0f, 1.0f, 1.0f, 1.0f)), 10.0f * scale);
        const ImVec4 shade = scaled(color(Background), 0.5f);
        scrim(ImRect(art.Min.x, art.Max.y - 130.0f, art.Max.x, art.Max.y), ImVec4(shade.x, shade.y, shade.z, 0.7f), 10.0f, ImDrawFlags_RoundCornersBottom);
    } else {
        gradient(art, ImLerp(color(Background), color(Accent), 0.24f), ImLerp(color(Background), color(Accent), 0.04f), 10.0f);
        text(IconHero, art.GetCenter() - ImVec2(16.0f, 16.0f), col(Accent), logo());
    }

    text(Title, ImVec2(area.Min.x, area.Min.y + 2.0f), col(Text), menu.options.title.c_str());
    text(Caption, ImVec2(area.Min.x, area.Min.y + 29.0f), col(Unselected), info.game.c_str());

    struct Row {
        const char* glyph;
        const char* label;
        const std::string* value;
    };
    const Row rows[] = {{icon::shieldCheck, "Status", &info.status}, {icon::packageVariantClosed, "Product", &info.product}, {icon::clockOutline, "Time left", &info.expires}, {icon::update, "Last update", &info.updated}};
    float y = area.Min.y + 58.0f;
    float shown = 0.0f;
    for (const Row& row : rows)
        shown += row.value->empty() ? 0.0f : 1.0f;
    if (shown > 0.0f) {
        const ImRect card(area.Min.x, y, right, y + shown * 40.0f);
        shadow(card, 8.0f);
        fill(card, col(ElementFill), 8.0f);
        for (const Row& row : rows) {
            if (row.value->empty())
                continue;
            const ImVec4 tint = row.value == &info.status ? tone(info.statusLevel) : color(Text);
            const float w = ImFloor(width(Body, row.value->c_str()) + 0.5f);
            if (y > card.Min.y)
                fill(ImRect(card.Min.x + 12.0f, y, card.Max.x - 12.0f, y + 1.0f), col(Text, 0.045f));
            text(IconMedium, ImVec2(card.Min.x + 12.0f, y + 12.0f), col(Unselected), row.glyph);
            text(Body, ImVec2(card.Min.x + 36.0f, y + 13.0f), col(Unselected), row.label);
            text(Body, ImVec2(card.Max.x - 12.0f - w, y + 13.0f), col(tint), row.value->c_str());
            y += 40.0f;
        }
    }

    const ImRect button(area.Min.x, area.Max.y - 38.0f, right, area.Max.y);
    const ImRect notice(area.Min.x, button.Min.y - 33.0f, right, button.Min.y - 13.0f);
    pushClip(notice);
    text(Caption, ImVec2(notice.Min.x + 1.0f, notice.Min.y + 2.0f), col(Warning, ImSaturate((time - failed) / 0.25f)), loadError.c_str());
    fadeRight(ImRect(notice.Max.x - 24.0f, notice.Min.y, notice.Max.x, notice.Max.y), color(Background), color(Background));
    popClip();

    const ImGuiID id = ImHashStr("loader.launch");
    const bool idle = phase == Phase::Idle && staged;
    bool hovered = false;
    bool held = false;
    const bool entered = dock >= 1.0f && !blocked && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false));
    const bool pressed = press(id, button, &hovered, &held) || entered;
    const float busy = tween(child(id, 1), idle ? 0.0f : 1.0f, 0.25f);
    const float glow = tween(child(id, 2), !idle ? 0.0f : held ? -0.6f : hovered ? 1.0f : 0.0f, 0.15f);
    const float base = alpha;
    if (busy > 0.0f) {
        alpha = base * busy;
        field(button, 0.0f, 8.0f);
        const float edge = button.Min.x + button.GetWidth() * loadShown;
        char percent[8];
        std::snprintf(percent, sizeof percent, "%d%%", static_cast<int>(loadShown * 100.0f + 0.5f));
        const float extent = ImCeil(width(Body, "0")) * static_cast<float>(std::strlen(percent) - 1) + ImCeil(width(Body, "%"));
        const float figure = button.Max.x - 14.0f - extent;
        for (int pass = 0; pass < 2; ++pass) {
            pushClip(pass ? ImRect(button.Min.x, button.Min.y, edge, button.Max.y) : ImRect(edge, button.Min.y, button.Max.x, button.Max.y));
            if (pass) {
                gradient(button, color(Accent), shaded(color(Accent)), 8.0f);
                const float sweep = button.Min.x - 80.0f + std::fmod(time * 240.0f, button.GetWidth() + 160.0f);
                const ImU32 sheen = col(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), 0.16f);
                draw->AddRectFilledMultiColor(px(ImVec2(sweep - 40.0f, button.Min.y)), px(ImVec2(sweep, button.Max.y)), 0, sheen, sheen, 0);
                draw->AddRectFilledMultiColor(px(ImVec2(sweep, button.Min.y)), px(ImVec2(sweep + 40.0f, button.Max.y)), sheen, 0, 0, sheen);
            }
            const ImU32 ink = col(pass ? onAccent() : color(Text));
            digits(Body, ImVec2(figure, button.Min.y + 12.0f), ink, percent);
            pushClip(ImRect(button.Min.x, button.Min.y, figure - 10.0f, button.Max.y));
            text(Body, ImVec2(button.Min.x + 14.0f, button.Min.y + 12.0f), ink, activity.empty() ? "Loading" : activity.c_str());
            popClip();
            popClip();
        }
    }
    if (busy < 1.0f) {
        alpha = base * (1.0f - busy);
        const ImVec4 tint = scaled(color(Accent), 0.98f + 0.06f * glow);
        const float x = ImFloor(button.GetCenter().x - (ImFloor(width(Body, "Load") + 0.5f) + 22.0f) * 0.5f);
        shadow(button, 8.0f, scaled(color(Accent), 0.5f), 6.0f, 0.07f);
        gradient(button, tint, shaded(tint), 8.0f);
        text(IconMedium, ImVec2(x, button.Min.y + 11.0f), col(onAccent()), icon::play);
        text(Body, ImVec2(x + 22.0f, button.Min.y + 12.0f), col(onAccent()), "Load");
    }
    alpha = base;
    if (pressed && idle) {
        phase = Phase::Loading;
        loadTarget = loadShown = 0.0f;
        activity.clear();
        loadError.clear();
        if (launch)
            launch();
    }
}

void State::loaderLayer() {
    if (dock <= 0.0f)
        return;
    const std::string& invite = menu.loader.discord;
    const ImVec2 display = ImGui::GetIO().DisplaySize / scale;
    const ImVec2 extent(600.0f, 344.0f);
    const ImVec2 origin = ImFloor((display - extent) * 0.5f + cardShift / scale + ImVec2(shake(time - failed), 0.0f));
    const ImRect box(origin, origin + extent);
    const ImRect rail(box.Min, ImVec2(box.Min.x + 56.0f, box.Max.y));
    alpha = opacity(dock);
    beginLayer("##blossom.loader", box, staged ? 0 : ImGuiWindowFlags_NoInputs, true);
    const bool grabbed = staged && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    blocked = !staged;
    panel(box, color(Background), 10.0f);
    fill(rail, col(Sidebar), 10.0f, ImDrawFlags_RoundCornersLeft);
    text(IconLarge, ImVec2(rail.Min.x + 18.0f, rail.Min.y + 18.0f), col(Accent), logo());

    float slot = rail.Max.y - 46.0f;
    if (menu.onUnload) {
        if (railButton(ImHashStr("loader.exit"), ImRect(rail.Min.x + 10.0f, slot, rail.Max.x - 10.0f, slot + 36.0f), icon::power))
            menu.onUnload();
        slot -= 40.0f;
    }
    const auto shell = ImGui::GetPlatformIO().Platform_OpenInShellFn;
    if (!invite.empty() && railButton(ImHashStr("loader.discord"), ImRect(rail.Min.x + 10.0f, slot, rail.Max.x - 10.0f, slot + 36.0f), icon::discord) && shell)
        shell(ImGui::GetCurrentContext(), invite.c_str());

    loaderContent(ImRect(rail.Max.x + 20.0f, box.Min.y + 20.0f, box.Max.x - 20.0f, box.Max.y - 20.0f));
    drag(cardDragging, cardDrag, cardShift, ImVec2(0.0f, 0.0f), grabbed && !ImGui::IsAnyItemHovered());
    blocked = false;
    pop(box.GetCenter(), dock);
    endLayer();
    alpha = 1.0f;
}

void State::watermark() {
    const Options& ui = menu.options;
    const float t = tween(ImHashStr("watermark"), ui.watermark && !sealed() ? 1.0f : 0.0f);
    if (t <= 0.01f)
        return;
    const int seconds = static_cast<int>(ImGui::GetTime() - started);
    char clock[16];
    std::snprintf(clock, sizeof clock, "%02d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
    const float product = ImFloor(width(Body, ui.product.c_str()) + 0.5f);
    const float digit = ImCeil(width(Body, "0"));
    const float colon = ImCeil(width(Body, ":"));
    const ImRect box(16.0f, 16.0f, 72.0f + product + digit * 6.0f + colon * 2.0f, 46.0f);
    alpha = t;
    beginLayer("##blossom.watermark", box, ImGuiWindowFlags_NoInputs, false);
    fill(box, col(Background), 8.0f);
    stroke(box, col(Outline), 8.0f);
    const float x = box.Min.x + 31.0f;
    text(IconBadge, ImVec2(box.Min.x + 7.0f, box.Min.y + 6.0f), col(Accent), logo());
    text(Body, ImVec2(x, box.Min.y + 8.0f), col(Text), ui.product.c_str());
    fill(ImRect(x + product + 8.0f, box.Min.y + 9.0f, x + product + 9.0f, box.Max.y - 9.0f), col(Unselected, 0.3f));
    digits(Body, ImVec2(x + product + 16.0f, box.Min.y + 8.0f), col(Text), clock);
    endLayer();
    alpha = 1.0f;
}

void State::hotkeys() {
    const Options& ui = menu.options;
    const float t = tween(ImHashStr("hotkeys"), ui.keybindList && !sealed() ? 1.0f : 0.0f);
    if (t <= 0.01f)
        return;
    const ImVec2 origin = hotkeyPosition;
    const float headerWidth = ImFloor(width(Body, "Hotkeys") + 0.5f) + 38.0f;
    float widest = headerWidth;
    char buffer[96];
    for (Element* e : binds) {
        std::snprintf(buffer, sizeof buffer, "%s - %s", e->keyName.c_str(), keyLabel(e->key->key));
        widest = ImMax(widest, ImFloor(width(Body, buffer) + 0.5f) + 16.0f);
    }
    const ImRect area(origin.x - 30.0f, origin.y, origin.x + widest + 4.0f, origin.y + 31.0f + static_cast<float>(binds.size()) * 33.0f);
    alpha = t;
    beginLayer("##blossom.hotkeys", area, menu.open ? 0 : ImGuiWindowFlags_NoInputs, false);
    const ImRect header(origin.x, origin.y, origin.x + headerWidth, origin.y + 27.0f);
    bool held = false;
    press(ImHashStr("hotkeys.drag"), header, nullptr, &held);
    if (held)
        hotkeyPosition += ImGui::GetIO().MouseDelta / scale;
    fill(header, col(Background), 8.0f);
    stroke(header, col(Outline), 8.0f);
    text(IconMedium, ImVec2(header.Min.x + 9.0f, header.Min.y + 5.0f), col(Accent), icon::keyVariant);
    text(Body, ImVec2(header.Min.x + 31.0f, header.Min.y + 7.0f), col(Text), "Hotkeys");
    float y = header.Max.y + 9.0f;
    for (Element* e : binds) {
        const bool active = e->toggle ? *e->toggle : e->key->key != ImGuiKey_None && ImGui::IsKeyDown(e->key->key);
        const float shown = tween(child(e->id, 70), !ui.hideDisabledKeybinds || active ? 1.0f : 0.0f);
        if (shown > 0.01f) {
            std::snprintf(buffer, sizeof buffer, "%s - %s", e->keyName.c_str(), keyLabel(e->key->key));
            const float left = origin.x - (1.0f - shown) * 24.0f;
            const ImRect pill(left, y, left + ImFloor(width(Body, buffer) + 0.5f) + 16.0f, y + 26.0f);
            const float lit = tween(child(e->id, 71), active ? 1.0f : 0.0f);
            alpha = t * shown;
            fill(pill, col(Background), 8.0f);
            stroke(pill, col(Outline), 8.0f);
            fill(ImRect(pill.Min.x + 1.0f, pill.Min.y + 7.0f, pill.Min.x + 2.0f, pill.Max.y - 7.0f), col(ImLerp(color(Unselected), color(Accent), lit)));
            text(Body, ImVec2(pill.Min.x + 9.0f, pill.Min.y + 6.0f), col(ImLerp(color(Unselected), color(Text), lit)), buffer);
        }
        y += 33.0f * shown;
    }
    endLayer();
    alpha = 1.0f;
}

void State::notifications() {
    if (toasts.empty())
        return;
    const ImVec2 display = ImGui::GetIO().DisplaySize / scale;
    const int origin = menu.options.notificationOrigin;
    const bool bottom = origin >= 3;
    const int side = origin % 3;
    const float life = 3.2f;
    float y = bottom ? display.y - 16.0f : menu.options.watermark ? 56.0f : 16.0f;
    beginLayer("##blossom.toasts", ImRect(ImVec2(0.0f, 0.0f), display), ImGuiWindowFlags_NoInputs, true);
    for (const Toast& toast : toasts) {
        const float age = time - toast.born;
        const float shown = ease(easing(), age / 0.4f) * (1.0f - ease(Easing::Quad, (age - life + 0.4f) / 0.4f));
        const bool full = !toast.body.empty();
        const float w = ImFloor(ImMax(width(Body, toast.title.c_str()), full ? width(Caption, toast.body.c_str()) : 0.0f) + 0.5f) + 22.0f;
        const float h = full ? 48.0f : 30.0f;
        const float x = side == 0 ? 16.0f : side == 1 ? ImFloor((display.x - w) * 0.5f) : display.x - 16.0f - w;
        const float slide = (1.0f - shown) * (side == 0 ? -24.0f : side == 2 ? 24.0f : 0.0f);
        const float top = (bottom ? y - h : y) + (side == 1 ? (1.0f - shown) * (bottom ? 12.0f : -12.0f) : 0.0f);
        const ImRect card(x + slide, top, x + slide + w, top + h);
        alpha = shown;
        fill(card, col(Background), 6.0f);
        stroke(card, col(Outline), 6.0f);
        text(Body, ImVec2(card.Min.x + 11.0f, card.Min.y + 8.0f), col(Text), toast.title.c_str());
        if (full)
            text(Caption, ImVec2(card.Min.x + 11.0f, card.Min.y + 25.0f), col(Unselected), toast.body.c_str());
        y += (bottom ? -1.0f : 1.0f) * (h + 8.0f) * ImSaturate(1.0f - (age - life) / 0.25f);
    }
    alpha = 1.0f;
    endLayer();
    toasts.erase(std::remove_if(toasts.begin(), toasts.end(), [&](const Toast& toast) { return time - toast.born > life + 0.25f; }), toasts.end());
}

}

namespace blossom {

Control& Control::keybind(std::string_view flag, ImGuiKey key, Keybind::Mode mode, std::string_view listName) {
    element->bind(state->slot(flag, Keybind{key, mode}), listName.empty() ? std::string_view(element->label) : listName);
    element->keyFlag = flag;
    return *this;
}

Control& Control::color(std::string_view flag, const ImVec4& value) {
    element->color(state->slot(flag, Color{value}));
    element->colorFlags.emplace_back(flag);
    return *this;
}

Control& Control::keybind(std::string_view flag, Keybind* variable, std::string_view listName) {
    element->bind(state->bind(flag, *variable), listName.empty() ? std::string_view(element->label) : listName);
    element->keyFlag = flag;
    return *this;
}

Control& Control::color(std::string_view flag, Color* variable) {
    element->color(state->bind(flag, *variable));
    element->colorFlags.emplace_back(flag);
    return *this;
}

Control& Control::tooltip(std::string_view text) {
    element->tip(text);
    return *this;
}

Control& Control::visibleIf(std::string_view toggleFlag) {
    element->when(state->slot(toggleFlag, false));
    return *this;
}

Control& Control::onChange(std::function<void()> callback) {
    element->notify(std::move(callback));
    return *this;
}

Control& Control::popup(const std::function<void(Section&)>& build) {
    detail::Section scratch;
    Section handle(state, &scratch);
    build(handle);
    element->popup.assign(std::make_move_iterator(scratch.elements.begin()), std::make_move_iterator(scratch.elements.end()));
    return *this;
}

Control& Control::half() {
    element->join();
    return *this;
}

Control& Control::searchable() {
    element->searchable = true;
    return *this;
}

Control& Control::fill() {
    element->fill();
    return *this;
}

Control Section::toggle(std::string_view label, std::string_view flag, bool value) {
    return Control(state, &state->add(section->elements, detail::toggle(label, state->slot(flag, value)), flag));
}

Control Section::slider(std::string_view label, std::string_view flag, float value, float min, float max, std::string_view format, float step) {
    return Control(state, &state->add(section->elements, detail::slider(label, state->slot(flag, value), min, max, format, step), flag));
}

Control Section::range(std::string_view label, std::string_view flag, Range value, float min, float max, std::string_view format, float step) {
    return Control(state, &state->add(section->elements, detail::range(label, state->slot(flag, value), min, max, format, step), flag));
}

Control Section::dropdown(std::string_view label, std::string_view flag, std::vector<std::string> options, int selected) {
    return Control(state, &state->add(section->elements, detail::dropdown(label, state->slot(flag, selected), std::move(options)), flag));
}

Control Section::multi(std::string_view label, std::string_view flag, std::vector<std::string> options, unsigned selected) {
    return Control(state, &state->add(section->elements, detail::multi(label, state->slot(flag, selected), std::move(options)), flag));
}

Control Section::textbox(std::string_view label, std::string_view flag, std::string_view hint) {
    return Control(state, &state->add(section->elements, detail::textbox(label, state->slot(flag, std::string()), hint), flag));
}

Control Section::list(std::string_view label, std::string_view flag, std::vector<std::string>& items) {
    return Control(state, &state->add(section->elements, detail::list(label, items, state->slot(flag, -1)), flag));
}

Control Section::toggle(std::string_view label, std::string_view flag, bool* variable) {
    return Control(state, &state->add(section->elements, detail::toggle(label, state->bind(flag, *variable)), flag));
}

Control Section::slider(std::string_view label, std::string_view flag, float* variable, float min, float max, std::string_view format, float step) {
    return Control(state, &state->add(section->elements, detail::slider(label, state->bind(flag, *variable), min, max, format, step), flag));
}

Control Section::range(std::string_view label, std::string_view flag, Range* variable, float min, float max, std::string_view format, float step) {
    return Control(state, &state->add(section->elements, detail::range(label, state->bind(flag, *variable), min, max, format, step), flag));
}

Control Section::dropdown(std::string_view label, std::string_view flag, int* variable, std::vector<std::string> options) {
    return Control(state, &state->add(section->elements, detail::dropdown(label, state->bind(flag, *variable), std::move(options)), flag));
}

Control Section::multi(std::string_view label, std::string_view flag, unsigned* variable, std::vector<std::string> options) {
    return Control(state, &state->add(section->elements, detail::multi(label, state->bind(flag, *variable), std::move(options)), flag));
}

Control Section::textbox(std::string_view label, std::string_view flag, std::string* variable, std::string_view hint) {
    return Control(state, &state->add(section->elements, detail::textbox(label, state->bind(flag, *variable), hint), flag));
}

Control Section::list(std::string_view label, std::string_view flag, int* variable, std::vector<std::string>& items) {
    return Control(state, &state->add(section->elements, detail::list(label, items, state->bind(flag, *variable)), flag));
}

Control Section::button(std::string_view label, std::function<void()> action, ButtonStyle style) {
    return Control(state, &state->add(section->elements, detail::button(label, std::move(action), style)));
}

Control Section::label(std::string_view title, std::string_view description) {
    return Control(state, &state->add(section->elements, description.empty() ? detail::row(title) : detail::label(title, description)));
}

Control Section::divider(std::string_view label) {
    return Control(state, &state->add(section->elements, detail::divider(label)));
}

Section& Section::subtitle(std::string_view text) {
    section->subtitle = text;
    return *this;
}

Section& Section::fill(float weight) {
    section->fill = weight;
    return *this;
}

Tab Tab::page(std::string_view name) {
    detail::Page* target = tab->pages.size() == 1 && tab->pages.front().name.empty() && tab->pages.front().sections.empty() ? &tab->pages.front() : &tab->pages.emplace_back();
    target->name = name;
    return Tab(state, tab, target);
}

Section Tab::section(std::string_view title, int column, const char* icon) {
    detail::Section& created = current->sections.emplace_back();
    created.title = title;
    created.icon = icon ? icon : "";
    created.column = created.home = column;
    created.id = state->nextId();
    state->dirty = true;
    return Section(state, &created);
}

Menu::Menu() {
    theme = detail::makeTheme(detail::presets[0]);
    state = std::make_unique<detail::State>(*this);
}

Menu::~Menu() = default;

Tab Menu::tab(std::string_view category, std::string_view name, const char* icon) {
    detail::Tab& created = state->tabs.emplace_back();
    created.category = category;
    created.name = name;
    created.icon = icon ? icon : "";
    state->dirty = true;
    return Tab(state.get(), &created, &created.pages.emplace_back());
}

Tab Menu::settingsTab(std::string_view category, std::string_view name) {
    Tab created = tab(category, name, icon::cog);
    state->settingsPage(state->tabs.back().pages.front());
    return created;
}

void Menu::initialize(float scale) {
    detail::State& s = *state;
    s.scale = scale;
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    if (atlas->Fonts.empty())
        atlas->AddFontDefault();
    static const ImWchar textRange[] = {0x0020, 0x00FF, 0x2013, 0x2026, 0};
    ImFontGlyphRangesBuilder glyphs;
    for (const char* glyph : {s.logo(), icon::magnify, icon::cog, icon::layout, icon::refresh, icon::arrowUp, icon::arrowDown, icon::keyboardReturn, icon::keyVariant, icon::power, icon::discord, icon::play, icon::shieldCheck, icon::packageVariantClosed, icon::clockOutline, icon::update})
        glyphs.AddText(glyph);
    for (const detail::Tab& tab : s.tabs) {
        glyphs.AddText(tab.icon.c_str());
        for (const detail::Page& page : tab.pages)
            for (const detail::Section& section : page.sections)
                glyphs.AddText(section.icon.c_str());
    }
    s.iconRanges.clear();
    glyphs.BuildRanges(&s.iconRanges);
    std::string iconData;
    for (const char* chunk : assets::iconFont)
        iconData += chunk;
    for (int i = 0; i < detail::FontCount; ++i) {
        const bool symbols = i >= detail::IconSmall;
        const bool raised = i == detail::Body || i == detail::Caption;
        ImFontConfig config;
        config.OversampleH = 2;
        config.OversampleV = raised ? 4 : 1;
        config.GlyphOffset.y = raised ? -0.25f * scale : 0.0f;
        config.PixelSnapH = symbols;
        s.fonts[i] = atlas->AddFontFromMemoryCompressedBase85TTF(symbols ? iconData.c_str() : assets::textFont, detail::fontSizes[i] * scale, &config, symbols ? s.iconRanges.Data : textRange);
    }
    s.started = ImGui::GetTime();
    s.refreshFiles();
    const std::string startup = s.readFile(s.folder() / "autoload");
    s.autoLoad = !startup.empty() && loadConfig(startup);
}

void Menu::shutdown() {
    detail::State& s = *state;
    std::fill(std::begin(s.fonts), std::end(s.fonts), nullptr);
    s.toasts.clear();
    s.popups[0] = s.popups[1] = detail::Popup{};
    s.tweens.clear();
    s.tweenIndex.Clear();
}

bool Menu::has(std::string_view name) const {
    return state->references.count(std::string(name)) != 0;
}

std::vector<std::string> Menu::flags() const {
    std::vector<std::string> names;
    for (const auto& entry : state->references)
        names.push_back(entry.first);
    std::sort(names.begin(), names.end());
    return names;
}

Reference Menu::reference(std::string_view name) {
    const auto found = state->references.find(std::string(name));
    IM_ASSERT(found != state->references.end());
    return found->second;
}

std::string Menu::save() const {
    return state->serialize();
}

void Menu::load(std::string_view data) {
    state->deserialize(data);
}

bool Menu::saveConfig(std::string_view name) {
    const bool written = state->writeFile(state->folder() / (std::string(name) + ".cfg"), save());
    state->refreshFiles();
    return written;
}

bool Menu::loadConfig(std::string_view name) {
    const std::string data = state->readFile(state->folder() / (std::string(name) + ".cfg"));
    load(data);
    return !data.empty();
}

void Menu::requireLicense(std::function<void(std::string_view key)> verify, std::string_view key) {
    state->verify = std::move(verify);
    state->licenseKey = key;
    state->locked = true;
    state->gateFocus = true;
}

void Menu::acceptLicense() {
    std::lock_guard<std::mutex> guard(state->inboxMutex);
    state->inbox.verdict = 1;
}

void Menu::rejectLicense(std::string_view message) {
    std::lock_guard<std::mutex> guard(state->inboxMutex);
    state->inbox.verdict = 2;
    state->inbox.verdictMessage = message;
}

bool Menu::licensed() const {
    return !state->locked;
}

void Menu::requireLoader(std::function<void()> launch) {
    state->launch = std::move(launch);
    state->staged = true;
}

void Menu::progress(float fraction, std::string_view activity) {
    std::lock_guard<std::mutex> guard(state->inboxMutex);
    state->inbox.progress = ImSaturate(fraction);
    if (!activity.empty())
        state->inbox.activity = activity;
}

void Menu::finishLoading() {
    std::lock_guard<std::mutex> guard(state->inboxMutex);
    state->inbox.outcome = 1;
}

void Menu::failLoading(std::string_view message) {
    std::lock_guard<std::mutex> guard(state->inboxMutex);
    state->inbox.outcome = 2;
    state->inbox.outcomeMessage = message;
}

bool Menu::loaded() const {
    return !state->staged;
}

void Menu::notify(std::string_view title, std::string_view description) {
    detail::State& s = *state;
    if (s.toasts.size() >= 12)
        s.toasts.erase(s.toasts.begin());
    s.toasts.push_back(detail::Toast{std::string(title), std::string(description), s.time});
}

void Menu::dialog(std::string_view title, std::string_view body, std::function<void()> onConfirm) {
    state->dialog = detail::Dialog{std::string(title), std::string(body), std::move(onConfirm)};
    state->openModal(detail::State::Modal::Dialog);
}

void Menu::applyPreset(int index) {
    detail::State& s = *state;
    options.preset = ImClamp(index, 0, static_cast<int>(IM_ARRAYSIZE(detail::presets)) - 1);
    std::copy(std::begin(s.palette), std::end(s.palette), std::begin(s.paletteFrom));
    s.paletteStart = s.time;
    theme = detail::makeTheme(detail::presets[options.preset]);
}

void Menu::render() {
    detail::State& s = *state;
    if (!s.fonts[0])
        return;
    s.begin();
    s.backdrop();
    s.licenseGate();
    s.loaderLayer();
    if (s.reveal > 0.0f) {
        s.window();
        s.floatingSection();
        s.popupLayers();
        s.tooltipLayer();
    }
    s.watermark();
    s.hotkeys();
    s.notifications();
}

}
