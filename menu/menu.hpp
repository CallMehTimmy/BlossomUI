#pragma once

#include <imgui.h>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace blossom {

struct Keybind {
    enum class Mode { Toggle, Hold };

    ImGuiKey key = ImGuiKey_None;
    Mode mode = Mode::Toggle;
};

struct Color {
    ImVec4 value{1.0f, 1.0f, 1.0f, 1.0f};
    bool rainbow = false;
    bool fading = false;
};

struct Range {
    float low = 0.0f;
    float high = 1.0f;
};

using Reference = std::variant<bool*, float*, int*, unsigned*, std::string*, Keybind*, Color*, Range*>;

struct Theme {
    Color accent;
    Color background;
    Color sidebar;
    Color element;
    Color field;
    Color divider;
    Color outline;
    Color sectionOutline;
    Color text;
    Color unselected;
    Color valueText;
    Color subtitle;
    Color inactive;
    Color risky;
    Color warning;
};

struct Options {
    std::string title = "Blossom";
    std::string product = "blossom";
    std::string configDirectory = "blossom";
    const char* logo = nullptr;
    Keybind menuKey{ImGuiKey_Z};
    bool keybindList = true;
    bool hideDisabledKeybinds = true;
    bool watermark = true;
    bool optimisedDragging = true;
    int notificationOrigin = 0;
    int easingStyle = 6;
    float tweenSpeed = 0.4f;
    int preset = 0;
};

enum class ButtonStyle { Normal, Accent, Confirm };
enum class Level { Info, Success, Warning, Error };

struct Loader {
    std::string game = "Game";
    std::string status = "Undetected";
    Level statusLevel = Level::Success;
    std::string product;
    std::string expires;
    std::string updated;
    std::string discord;
    ImTextureID art{};
    ImVec2 artSize{2.0f, 3.0f};
};

namespace detail {
struct State;
struct Tab;
struct Page;
struct Section;
struct Element;
}

class Section;

class Control {
public:
    Control(detail::State* state, detail::Element* element) : state(state), element(element) {}

    Control& keybind(std::string_view flag, ImGuiKey key = ImGuiKey_None, Keybind::Mode mode = Keybind::Mode::Toggle, std::string_view listName = {});
    Control& keybind(std::string_view flag, Keybind* variable, std::string_view listName = {});
    Control& color(std::string_view flag, const ImVec4& value = ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    Control& color(std::string_view flag, Color* variable);
    Control& tooltip(std::string_view text);
    Control& visibleIf(std::string_view toggleFlag);
    Control& onChange(std::function<void()> callback);
    Control& popup(const std::function<void(Section&)>& build);
    Control& half();
    Control& searchable();
    Control& fill();

private:
    detail::State* state;
    detail::Element* element;
};

class Section {
public:
    Section(detail::State* state, detail::Section* section) : state(state), section(section) {}

    Control toggle(std::string_view label, std::string_view flag, bool value = false);
    Control toggle(std::string_view label, std::string_view flag, bool* variable);
    Control slider(std::string_view label, std::string_view flag, float value, float min, float max, std::string_view format = "%.0f", float step = 1.0f);
    Control slider(std::string_view label, std::string_view flag, float* variable, float min, float max, std::string_view format = "%.0f", float step = 1.0f);
    Control range(std::string_view label, std::string_view flag, Range value, float min, float max, std::string_view format = "%.0f", float step = 1.0f);
    Control range(std::string_view label, std::string_view flag, Range* variable, float min, float max, std::string_view format = "%.0f", float step = 1.0f);
    Control dropdown(std::string_view label, std::string_view flag, std::vector<std::string> options, int selected = 0);
    Control dropdown(std::string_view label, std::string_view flag, int* variable, std::vector<std::string> options);
    Control multi(std::string_view label, std::string_view flag, std::vector<std::string> options, unsigned selected = 0);
    Control multi(std::string_view label, std::string_view flag, unsigned* variable, std::vector<std::string> options);
    Control textbox(std::string_view label, std::string_view flag, std::string_view hint = {});
    Control textbox(std::string_view label, std::string_view flag, std::string* variable, std::string_view hint = {});
    Control list(std::string_view label, std::string_view flag, std::vector<std::string>& items);
    Control list(std::string_view label, std::string_view flag, int* variable, std::vector<std::string>& items);
    Control button(std::string_view label, std::function<void()> action, ButtonStyle style = ButtonStyle::Normal);
    Control label(std::string_view title, std::string_view description = {});
    Control divider(std::string_view label = {});

    Section& subtitle(std::string_view text);
    Section& fill(float weight = 1.0f);

private:
    detail::State* state;
    detail::Section* section;
};

class Tab {
public:
    Tab(detail::State* state, detail::Tab* tab, detail::Page* page) : state(state), tab(tab), current(page) {}

    Tab page(std::string_view name);
    Section section(std::string_view title, int column = 0, const char* icon = nullptr);

private:
    detail::State* state;
    detail::Tab* tab;
    detail::Page* current;
};

class Menu {
public:
    Menu();
    ~Menu();
    Menu(const Menu&) = delete;
    Menu& operator=(const Menu&) = delete;

    Tab tab(std::string_view category, std::string_view name, const char* icon);
    Tab settingsTab(std::string_view category, std::string_view name = "Settings");

    void initialize(float scale = 1.0f);
    void render();
    void shutdown();

    template <typename T>
    T& flag(std::string_view name) { return *std::get<T*>(reference(name)); }
    bool has(std::string_view name) const;
    std::vector<std::string> flags() const;

    std::string save() const;
    void load(std::string_view data);
    bool saveConfig(std::string_view name);
    bool loadConfig(std::string_view name);

    void requireLicense(std::function<void(std::string_view key)> verify, std::string_view key = {});
    void acceptLicense();
    void rejectLicense(std::string_view message);
    bool licensed() const;

    void requireLoader(std::function<void()> launch);
    void progress(float fraction, std::string_view activity = {});
    void finishLoading();
    void failLoading(std::string_view message);
    bool loaded() const;

    void notify(std::string_view title, std::string_view description = {});
    void dialog(std::string_view title, std::string_view body, std::function<void()> onConfirm);
    void applyPreset(int index);

    Options options;
    Theme theme;
    Loader loader;
    bool open = true;
    int selectedTab = 0;
    ImVec2 position{-1.0f, -1.0f};
    ImVec2 size{584.0f, 464.0f};
    std::function<void(std::string_view flag)> onChange;
    std::function<void()> onUnload;

private:
    Reference reference(std::string_view name);

    std::unique_ptr<detail::State> state;
};

}
