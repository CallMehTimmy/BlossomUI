#include "../menu/icons.hpp"
#include "../menu/menu.hpp"
#include "art.hpp"

#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <d3d11.h>
#include <wincodec.h>
#include <windows.h>
#include <wrl/client.h>

#include <chrono>
#include <future>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

using Microsoft::WRL::ComPtr;

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

struct Config {
    struct Ragebot {
        bool enabled = true;
        blossom::Keybind key{ImGuiKey_C};
        bool autoShoot = true;
        bool autoScope = true;
        bool autoStop = false;
        bool autoRevolver = true;
        bool autoCrouch = false;
        bool autoReload = false;
        bool forceHeadshot = false;
        bool autowall = true;
        float minDamage = 20.0f;
        float hitchance = 85.0f;
        blossom::Range damageRange{20.0f, 80.0f};
        int targetSelection = 0;
    } ragebot;

    struct SilentAim {
        bool enabled = false;
        blossom::Keybind key{ImGuiKey_V};
        bool useFov = true;
        bool drawFov = true;
        blossom::Color fovColor{ImVec4(0.87f, 0.87f, 0.87f, 1.0f)};
        float fovSize = 120.0f;
        float hitchance = 100.0f;
        int aimPoint = 0;
        bool prediction = true;
        float predictionAmount = 1.2f;
    } silentAim;

    struct AntiAim {
        bool enabled = false;
        blossom::Keybind key{ImGuiKey_B};
        int pitch = 0;
        unsigned yawModifiers = 0b00101;
        float yawOffset = 0.0f;
    } antiAim;

    struct Aimbot {
        bool enabled = true;
        bool visibleCheck = false;
        float smoothing = 50.0f;
        float fov = 90.0f;
        float delay = 40.0f;
        unsigned hitboxes = 0b0000101;
        int target = 0;
        std::string whitelist;
        blossom::Keybind aimKey{ImGuiKey_MouseRight, blossom::Keybind::Mode::Hold};
    } aimbot;

    struct Elements {
        blossom::Color primary{ImVec4(0.42f, 0.61f, 0.90f, 1.0f)};
        blossom::Color secondary{ImVec4(0.80f, 0.38f, 0.13f, 0.75f)};
        bool glow = true;
        blossom::Color glowColor{ImVec4(1.0f, 0.36f, 0.66f, 1.0f)};
        float glowSize = 8.0f;
        int glowStyle = 0;
    } elements;

    struct Players {
        bool boxes = true;
        blossom::Color boxColor{ImVec4(0.87f, 0.87f, 0.89f, 1.0f)};
        bool names = true;
        blossom::Color nameColor{ImVec4(0.87f, 0.87f, 0.89f, 1.0f)};
        bool healthBar = false;
        blossom::Color fullHealth{ImVec4(0.37f, 0.86f, 0.50f, 1.0f)};
        blossom::Color lowHealth{ImVec4(0.87f, 0.29f, 0.29f, 1.0f)};
        float maxDistance = 1000.0f;
    } players;

    struct Effects {
        bool fullbright = false;
        float brightness = 2.0f;
        blossom::Color ambient{ImVec4(0.48f, 0.48f, 0.55f, 1.0f)};
        float fieldOfView = 70.0f;
        bool noShake = true;
    } effects;

    struct Movement {
        bool speed = false;
        blossom::Keybind speedKey{ImGuiKey_X};
        float speedAmount = 50.0f;
        bool flight = true;
        blossom::Keybind flightKey{ImGuiKey_F};
        float flightSpeed = 50.0f;
        bool infiniteJump = false;
        bool noClip = false;
        blossom::Keybind noClipKey{ImGuiKey_N};
    } movement;

    struct Server {
        std::vector<std::string> players{"Pebblecobalt", "Billl", "Bloxxer", "Noob"};
        int selected = 0;
    } server;

    std::string scriptUrl;
};

static Config config;

static void buildMenu(blossom::Menu& menu) {
    using namespace blossom;

    Tab rage = menu.tab("Combat", "Rage", icon::aim);

    Section ragebot = rage.section("Ragebot", 0, icon::robot);
    ragebot.toggle("Enabled", "ragebot.enabled", &config.ragebot.enabled).keybind("ragebot.key", &config.ragebot.key, "Ragebot");
    ragebot.divider();
    ragebot.toggle("Auto Shoot", "ragebot.autoShoot", &config.ragebot.autoShoot);
    ragebot.toggle("Auto Scope", "ragebot.autoScope", &config.ragebot.autoScope);
    ragebot.toggle("Auto Stop", "ragebot.autoStop", &config.ragebot.autoStop);
    ragebot.toggle("Auto Revolver", "ragebot.autoRevolver", &config.ragebot.autoRevolver);
    ragebot.toggle("Auto Crouch", "ragebot.autoCrouch", &config.ragebot.autoCrouch);
    ragebot.toggle("Auto Reload", "ragebot.autoReload", &config.ragebot.autoReload);
    ragebot.toggle("Force Headshot", "ragebot.forceHeadshot", &config.ragebot.forceHeadshot);
    ragebot.divider();
    ragebot.toggle("Autowall", "ragebot.autowall", &config.ragebot.autowall);
    ragebot.slider("Min Damage", "ragebot.minDamage", &config.ragebot.minDamage, 0.0f, 100.0f, "%.0fhp");
    ragebot.slider("Hitchance", "ragebot.hitchance", &config.ragebot.hitchance, 0.0f, 100.0f, "%.0f%%");
    ragebot.range("Damage Range", "ragebot.damageRange", &config.ragebot.damageRange, 0.0f, 100.0f, "%.0fhp");
    ragebot.divider();
    ragebot.dropdown("Target Selection", "ragebot.targetSelection", &config.ragebot.targetSelection, {"Closest to Crosshair", "Lowest Health", "Highest Threat", "Closest Distance"});

    Section silentAim = rage.section("Silent Aim", 1, icon::cartridge);
    silentAim.toggle("Enabled", "silentAim.enabled", &config.silentAim.enabled).keybind("silentAim.key", &config.silentAim.key, "Silent Aim");
    silentAim.divider();
    silentAim.toggle("Use FOV", "silentAim.useFov", &config.silentAim.useFov);
    silentAim.toggle("Draw FOV", "silentAim.drawFov", &config.silentAim.drawFov).color("silentAim.fovColor", &config.silentAim.fovColor);
    silentAim.slider("FOV Size", "silentAim.fovSize", &config.silentAim.fovSize, 0.0f, 500.0f, "%.0fpx");
    silentAim.divider();
    silentAim.slider("Hitchance", "silentAim.hitchance", &config.silentAim.hitchance, 0.0f, 100.0f, "%.0f%%");
    silentAim.dropdown("Aim Point", "silentAim.aimPoint", &config.silentAim.aimPoint, {"Head", "Neck", "Chest", "Stomach", "Pelvis"});
    silentAim.toggle("Prediction", "silentAim.prediction", &config.silentAim.prediction);
    silentAim.slider("Prediction Amount", "silentAim.predictionAmount", &config.silentAim.predictionAmount, 0.0f, 5.0f, "%.1fx", 0.1f);

    Section antiAim = rage.section("Anti Aim", 1, icon::wrench);
    antiAim.subtitle("Desync & angles");
    antiAim.toggle("Enabled", "antiAim.enabled", &config.antiAim.enabled).keybind("antiAim.key", &config.antiAim.key, "Anti Aim");
    antiAim.divider();
    antiAim.dropdown("Pitch", "antiAim.pitch", &config.antiAim.pitch, {"Down", "Up", "Zero", "Random"});
    antiAim.multi("Yaw Modifiers", "antiAim.yawModifiers", &config.antiAim.yawModifiers, {"Jitter", "Spin", "Sway", "Offset", "Random"});
    antiAim.slider("Yaw Offset", "antiAim.yawOffset", &config.antiAim.yawOffset, -180.0f, 180.0f, "%.0f\xC2\xB0");

    Tab legit = menu.tab("Combat", "Legit", icon::cartridge);

    std::vector<std::string> targets;
    for (int i = 1; i <= 20; ++i)
        targets.push_back("Option " + std::to_string(i));

    Section aimbot = legit.section("Aimbot");
    aimbot.toggle("Enabled", "aimbot.enabled", &config.aimbot.enabled);
    aimbot.toggle("Visible Check", "aimbot.visibleCheck", &config.aimbot.visibleCheck);
    aimbot.slider("Smoothing", "aimbot.smoothing", &config.aimbot.smoothing, 0.0f, 100.0f, "%.0f%%");
    aimbot.slider("FOV", "aimbot.fov", &config.aimbot.fov, 0.0f, 360.0f, "%.0f\xC2\xB0").half();
    aimbot.slider("Delay", "aimbot.delay", &config.aimbot.delay, 0.0f, 500.0f, "%.0fms");
    aimbot.multi("Hitboxes", "aimbot.hitboxes", &config.aimbot.hitboxes, {"Head", "Neck", "Chest", "Stomach", "Pelvis", "Arms", "Legs"});
    aimbot.dropdown("Target (Search)", "aimbot.target", &config.aimbot.target, targets).searchable();
    aimbot.textbox("Whitelist", "aimbot.whitelist", &config.aimbot.whitelist, "Player name...");
    aimbot.label("Aim Key").keybind("aimbot.aimKey", &config.aimbot.aimKey, "Aim Key");

    Section elements = legit.section("Elements", 1);
    elements.button("Button", [&menu] { menu.notify("Button pressed"); }).half();
    elements.button("Accent", [&menu] { menu.notify("Accent pressed"); }, ButtonStyle::Accent);
    elements.button("Open Popup", [&menu] {
        menu.dialog("Reset all settings?", "Every toggle, slider and keybind goes back to its default.", [&menu] {
            config = Config{};
            menu.notify("Settings reset");
        });
    });
    elements.button("Confirm Button", [&menu] { menu.notify("Confirmed"); }, ButtonStyle::Confirm);
    elements.label("Colors").color("elements.primary", &config.elements.primary).color("elements.secondary", &config.elements.secondary);
    elements.toggle("Glow", "elements.glow", &config.elements.glow).color("elements.glowColor", &config.elements.glowColor).popup([](Section& popup) {
        popup.slider("Glow Size", "elements.glowSize", &config.elements.glowSize, 0.0f, 24.0f, "%.0fpx");
        popup.dropdown("Glow Style", "elements.glowStyle", &config.elements.glowStyle, {"Soft", "Hard", "Neon"});
    });
    elements.label("Label", "A label with a description under it");
    elements.divider();
    elements.divider("Notifications");
    elements.button("Notify", [&menu] { menu.notify("Settings saved"); }).half();
    elements.button("Notify Full", [&menu] { menu.notify("Config loaded", "Rage, Legit and Visuals were updated"); });

    Tab visuals = menu.tab("Visuals", "Players", icon::emoticon);

    Section esp = visuals.section("Players");
    esp.toggle("Boxes", "players.boxes", &config.players.boxes).color("players.boxColor", &config.players.boxColor);
    esp.toggle("Names", "players.names", &config.players.names).color("players.nameColor", &config.players.nameColor);
    esp.toggle("Health Bar", "players.healthBar", &config.players.healthBar);
    esp.label("Full Health").color("players.fullHealth", &config.players.fullHealth).visibleIf("players.healthBar");
    esp.label("Low Health").color("players.lowHealth", &config.players.lowHealth).visibleIf("players.healthBar");
    esp.slider("Max Distance", "players.maxDistance", &config.players.maxDistance, 0.0f, 2000.0f, "%.0fm", 10.0f);

    Tab effects = menu.tab("Visuals", "Effects", icon::earth);

    Section world = effects.section("World");
    world.toggle("Fullbright", "effects.fullbright", &config.effects.fullbright);
    world.slider("Brightness", "effects.brightness", &config.effects.brightness, 0.0f, 10.0f, "%.0f");
    world.label("Ambient").color("effects.ambient", &config.effects.ambient);

    Section camera = effects.section("Camera", 1);
    camera.slider("Field Of View", "effects.fieldOfView", &config.effects.fieldOfView, 30.0f, 120.0f, "%.0f\xC2\xB0");
    camera.toggle("No Shake", "effects.noShake", &config.effects.noShake);

    Tab movement = menu.tab("Player", "Movement", icon::emoticon);
    Tab general = movement.page("General");

    Section speed = general.section("Speed");
    speed.toggle("Enabled", "movement.speed", &config.movement.speed).keybind("movement.speedKey", &config.movement.speedKey, "Speed");
    speed.slider("Speed", "movement.speedAmount", &config.movement.speedAmount, 0.0f, 250.0f, "%.0f");

    Section flight = general.section("Flight", 1);
    flight.toggle("Enabled", "movement.flight", &config.movement.flight).keybind("movement.flightKey", &config.movement.flightKey, "Fly");
    flight.slider("Speed", "movement.flightSpeed", &config.movement.flightSpeed, 0.0f, 250.0f, "%.0f");

    Tab other = movement.page("Other");

    Section misc = other.section("Other");
    misc.toggle("Infinite Jump", "movement.infiniteJump", &config.movement.infiniteJump);
    misc.toggle("No Clip", "movement.noClip", &config.movement.noClip).keybind("movement.noClipKey", &config.movement.noClipKey, "No Clip");

    Tab exploits = menu.tab("Player", "Exploits", icon::bomb);

    Section server = exploits.section("Server");
    server.fill();
    server.list("Players", "server.selected", &config.server.selected, config.server.players).fill();
    server.button("Refresh", [&menu] { menu.notify("Players refreshed"); });

    Tab plugins = menu.tab("Player", "Plugins", icon::file);

    Section scripts = plugins.section("Scripts");
    scripts.textbox("Script Url", "scripts.url", &config.scriptUrl, "https://...");
    scripts.button("Load", [&menu] { menu.notify("Script loaded", config.scriptUrl); });

    menu.settingsTab("Player");
}

static bool checkLicense(const std::string& key) {
    std::this_thread::sleep_for(std::chrono::milliseconds(900));
    return key == "BLOSSOM-DEMO";
}

struct LoadStep {
    const char* activity;
    int milliseconds;
};

static const LoadStep loadSteps[] = {
    {"Loading driver", 1000},
    {"Waiting for Rob Run", 900},
    {"Injecting", 1000},
    {"Starting cheat", 500},
};

static void startCheat(blossom::Menu& menu) {
    const float count = static_cast<float>(std::size(loadSteps));
    for (size_t i = 0; i < std::size(loadSteps); ++i) {
        menu.progress(static_cast<float>(i) / count, loadSteps[i].activity);
        std::this_thread::sleep_for(std::chrono::milliseconds(loadSteps[i].milliseconds));
    }
    menu.finishLoading();
}

static void runFeatures() {
    if (!config.silentAim.drawFov)
        return;
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddCircle(ImVec2(display.x * 0.5f, display.y * 0.5f), config.silentAim.fovSize, ImGui::ColorConvertFloat4ToU32(config.silentAim.fovColor.value), 96, 1.5f);
}

static ComPtr<ID3D11Device> device;
static ComPtr<ID3D11DeviceContext> context;
static ComPtr<IDXGISwapChain> swapChain;
static ComPtr<ID3D11RenderTargetView> target;
static UINT pendingWidth = 0;
static UINT pendingHeight = 0;

static void createTarget() {
    ComPtr<ID3D11Texture2D> buffer;
    swapChain->GetBuffer(0, IID_PPV_ARGS(&buffer));
    device->CreateRenderTargetView(buffer.Get(), nullptr, &target);
}

static ComPtr<ID3D11ShaderResourceView> createTexture(const unsigned char* data, size_t size, ImVec2& extent) {
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    UINT width = 0;
    UINT height = 0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(data), static_cast<DWORD>(size))) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) ||
        FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)) ||
        FAILED(converter->GetSize(&width, &height)))
        return nullptr;
    std::vector<BYTE> pixels(static_cast<size_t>(width) * height * 4);
    if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data())))
        return nullptr;

    D3D11_TEXTURE2D_DESC description{};
    description.Width = width;
    description.Height = height;
    description.MipLevels = 1;
    description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA initial{pixels.data(), width * 4, 0};
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    if (FAILED(device->CreateTexture2D(&description, &initial, &texture)) || FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &view)))
        return nullptr;
    extent = ImVec2(static_cast<float>(width), static_cast<float>(height));
    return view;
}

static LRESULT WINAPI windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
        return true;
    if (msg == WM_SIZE && wParam != SIZE_MINIMIZED) {
        pendingWidth = LOWORD(lParam);
        pendingHeight = HIWORD(lParam);
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    ImGui_ImplWin32_EnableDpiAwareness();
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return 1;
    WNDCLASSEXW windowClass{sizeof windowClass, CS_CLASSDC, windowProc, 0, 0, instance, nullptr, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr, L"BlossomExample", nullptr};
    RegisterClassExW(&windowClass);
    HWND hwnd = CreateWindowW(windowClass.lpszClassName, L"Blossom example", WS_OVERLAPPEDWINDOW, 80, 60, 1600, 900, nullptr, nullptr, instance, nullptr);

    DXGI_SWAP_CHAIN_DESC description{};
    description.BufferCount = 2;
    description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.OutputWindow = hwnd;
    description.SampleDesc.Count = 1;
    description.Windowed = TRUE;
    description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0};
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 1, D3D11_SDK_VERSION, &description, &swapChain, &device, nullptr, &context)))
        return 1;
    createTarget();
    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(device.Get(), context.Get());

    blossom::Menu menu;
    bool running = true;
    buildMenu(menu);
    menu.onUnload = [&running] { running = false; };

    std::future<void> verification;
    menu.requireLicense([&menu, &verification](std::string_view key) {
        verification = std::async(std::launch::async, [&menu, entered = std::string(key)] {
            if (checkLicense(entered))
                menu.acceptLicense();
            else
                menu.rejectLicense("Invalid license key");
        });
    });

    ImVec2 artSize(2.0f, 3.0f);
    const ComPtr<ID3D11ShaderResourceView> art = createTexture(gameArt, sizeof gameArt, artSize);
    menu.loader.game = "Rob Run";
    menu.loader.status = "Undetected";
    menu.loader.product = "Rob Run External";
    menu.loader.expires = "25 days";
    menu.loader.updated = "2 weeks ago";
    menu.loader.discord = "https://discord.gg/getblossom";
    menu.loader.art = static_cast<ImTextureID>(reinterpret_cast<intptr_t>(art.Get()));
    menu.loader.artSize = artSize;

    std::future<void> loading;
    menu.requireLoader([&menu, &loading] {
        loading = std::async(std::launch::async, [&menu] { startCheat(menu); });
    });
    menu.initialize(ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd));

    while (running) {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
            if (message.message == WM_QUIT)
                running = false;
        }
        if (pendingWidth && pendingHeight) {
            target.Reset();
            swapChain->ResizeBuffers(0, pendingWidth, pendingHeight, DXGI_FORMAT_UNKNOWN, 0);
            pendingWidth = pendingHeight = 0;
            createTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        runFeatures();
        menu.render();
        ImGui::Render();

        const float clear[4] = {0.13f, 0.14f, 0.17f, 1.0f};
        ID3D11RenderTargetView* views[] = {target.Get()};
        context->OMSetRenderTargets(1, views, nullptr);
        context->ClearRenderTargetView(target.Get(), clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        swapChain->Present(1, 0);
    }

    menu.shutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    DestroyWindow(hwnd);
    UnregisterClassW(windowClass.lpszClassName, instance);
    CoUninitialize();
    return 0;
}
