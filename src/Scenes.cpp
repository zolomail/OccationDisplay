#include "Scenes.h"

#include <WiFi.h>
#include <memory>

#include "WebUi.h"
#include "effects/ClearScreen.h"
#include "effects/SnowScape.h"
#include "effects/Stars.h"
#include "effects/FunkyLine.h"
#include "effects/Present.h"
#include "effects/FlyingText.h"
#include "effects/FireWorks.h"
#include "effects/ShowTime.h"
#include "effects/FlyingPng.h"
#include "effects/ShootingStar.h"
#include "effects/Circle.h"
#include "effects/ScrollText.h"
#include "effects/Blood.h"
#include "effects/BubblesInt.h"
#include "effects/Flames.h"
#include "effects/WeatherIcon.h"
#include "effects/MoonCycle.h"
#include "effects/WeatherTemp.h"
#include "effects/WaveSim.h"
#include "effects/BumpMap.h"
#include "effects/Hearts.h"
#include "effects/Object3D.h"
#include "effects/QrCode.h"
#include "effects/Border.h"
#include "effects/GolfHoleInOne.h"
#include "effects/SDFEffect.h"
#include "effects/Raycaster.h"
#include "effects/TreeSlice.h"
#include "effects/CalendarCandle.h"
#include "effects/CalendarScroll.h"
#include "effects/WindDebris.h"
#include "effects/Icicles.h"
#include "effects/WarpSpace.h"
#include "effects/VoxelSpace.h"
#include "effects/Aurora.h"

namespace {

constexpr char DEFAULT_SCROLL[] = "put your own text here --- \x80\x80\x80 --- ";

std::unique_ptr<Scene> s_active_scene;
SceneId                s_active_scene_id = SceneId::None;

std::unique_ptr<Scene> createScene(
    SceneId id,
    Adafruit_GFX& display,
    tm& current_time,
    const std::vector<std::pair<String, String>>* scoped_params)
{
    const int current_year = (current_time.tm_year >= 120) ? (current_time.tm_year + 1900) : 2020;
    auto scene = std::make_unique<Scene>(id, display, scoped_params);

    switch (id) {
        case SceneId::Welcome:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<Border>(2, Colors::WHITE, Colors::BLUE, BorderPattern::Dashed, 4, 1);
            scene->add_effect<FlyingText>("-OCCASION DISPLAY-", XPOS_CENTER, YPOS_CENTER, 0, 0, Colors::RED);
            break;

        case SceneId::SetupAp: {
            const String wifi_qr = String("WIFI:T:WPA;S:") + WebUi::apSsid() + ";P:" + WebUi::apPassword() + ";;";
            scene->add_effect<ClearScreen>();
            scene->add_effect<QrCode>(wifi_qr, 1, YPOS_CENTER, Colors::BLACK, color565(255, 255, 255), 1);
            if (WebUi::wifiError().length() > 0) {
                scene->add_effect<FlyingText>(WebUi::wifiError(), 35, 0, 0, 0, Colors::RED, TINY_WIDE_FONT);
            }
            scene->add_effect<FlyingText>(String("SSID : ") + WebUi::apSsid(), 35, 8, 0, 0, Colors::WHITE, TINY_WIDE_FONT);
            scene->add_effect<FlyingText>(String("Pass : ") + WebUi::apPassword(), 35, 16, 0, 0, Colors::WHITE, TINY_WIDE_FONT);
            scene->add_effect<FlyingText>(String("IpAdr: ") + WiFi.softAPIP().toString(), 35, 24, 0, 0, Colors::CYAN, TINY_WIDE_FONT);
            break;
        }

        case SceneId::WebUiQr: {
            const String ip_str = WiFi.localIP().toString();
            scene->add_effect<ClearScreen>();
            scene->add_effect<QrCode>("https://" + ip_str + "/", 2, YPOS_CENTER);
            scene->add_effect<FlyingText>("SCAN FOR WEB UI", 33, YPOS_1_QUART, 0, 0, Colors::CYAN, TINY_WIDE_FONT);
            scene->add_effect<FlyingText>("SSID: " + WiFi.SSID(), 33, YPOS_CENTER, 0, 0, Colors::WHITE, TINY_WIDE_FONT);
            scene->add_effect<FlyingText>(ip_str, 33, YPOS_3_QUART, 0, 0, Colors::WHITE, TINY_WIDE_FONT);
            break;
        }

        case SceneId::Flames: {
            const uint8_t cooling = static_cast<uint8_t>(scene->number("Cooling (Height)", 5, 2, 10));
            const bool custom_col = scene->select("Fire Style", 0, { "Classic DOOM", "Custom Color" }) == 1;
            const uint16_t flame_col = scene->color("Flame Color", color565(255, 90, 0));
            const uint16_t bg_col = scene->color("Background Color", Colors::BLACK);
            const int8_t wind = static_cast<int8_t>(scene->number("Wind", 0, -2, 2));
            scene->add_effect<Flames>(cooling, custom_col, flame_col, bg_col, wind);
            break;
        }

        case SceneId::WaterEffect:
            scene->add_effect<WaveSim>(
                static_cast<uint16_t>(scene->number("Rain Interval (0=Off)", 5, 0, 60)),
                scene->select("Speedboat", 1, { "Off", "On" }) == 1,
                scene->color("Water Color", color565(0, 140, 255)),
                static_cast<int16_t>(scene->number("Rain Strength", 520, 100, 1200)),
                static_cast<float>(scene->number("Boat Speed", 45, 1, 150)) * 0.001f,
                static_cast<uint8_t>(scene->number("Damping", 1, 1, 10))
            );
            scene->add_effect<ScrollText>(scene->text("Scroll Text", DEFAULT_SCROLL), YPOS_BOTTOM, -10, scene->color("Scroll Color", Colors::RED), scene->font("Scroll Font", TINY_WIDE_FONT));

            break;

        case SceneId::BumpMapEffect:
            scene->add_effect<BumpMap>(scene->color("Bump Color", Colors::ORANGE), scene->text("Bump Text", "OCCASION"), false);
            break;

        case SceneId::TrackmanTM5Beta:
            scene->add_effect<GolfHoleInOne>();
            scene->add_effect<FlyingText>(scene->text("Title", "Countdown to TM5 Beta"), XPOS_CENTER, 0, 0, 0, scene->color("Title Color", Colors::BLACK), scene->font("Title Font", TINY_WIDE_FONT));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_3_QUART, 0, 0, scene->color("Clock Color", Colors::ORANGE), scene->font("Clock Font", NORMAL_FONT), "dd hh:mm:ss", "2026-12-01 00:00:00", "Beta release!!");
            break;

        case SceneId::RaycasterEffect:
            scene->add_effect<Raycaster>(static_cast<float>(scene->number("Walk Speed", 45, 10, 120)) * 0.001f);
            break;

        case SceneId::TreeSliceEffect:
            scene->add_effect<TreeSlice>(
                static_cast<float>(scene->number("Pan Speed", 12, 0, 50)) * 0.001f,
                static_cast<float>(scene->number("Rotate Speed", 35, 0, 100)) * 0.001f,
                static_cast<int16_t>(scene->number("Tree Height", 180, 64, 320))
            );
            break;

        case SceneId::CalendarCandleScene:
            scene->add_effect<CalendarCandle>(
                current_time,
                scene->color("Candle Color", color565(250, 240, 210)),
                static_cast<int8_t>(scene->number("Preview Day (-1=Demo, 0=Auto)", 0, -1, 24)),
                static_cast<uint8_t>(scene->number("Flame Speed", 5, 1, 15))
            );
            break;

        case SceneId::CalendarScene: {
            static constexpr uint8_t HORIZON_MAP[] = { 0, 1, 2, 3, 7 };
            const uint8_t h_idx = scene->select("Time Horizon", 0, { "Web UI Default", "Today (1 day)", "Today & Tomorrow (2 days)", "3 Days", "7 Days" });
            const uint8_t horizon = HORIZON_MAP[h_idx < 5 ? h_idx : 0];
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, 2, 0, 0, scene->color("Clock Color", Colors::CYAN), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<CalendarScroll>(
                horizon,
                YPOS_3_QUART,
                -static_cast<int16_t>(scene->number("Scroll Speed", 10, 2, 30)),
                scene->color("Scroll Color", Colors::YELLOW),
                scene->font("Scroll Font", TINY_WIDE_FONT)
            );
            break;
        }

        case SceneId::Test:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<Stars>();
            scene->add_effect<FunkyLine>(0, 3, color565(255, 0, 0));
            scene->add_effect<FunkyLine>(5, 3, color565(255, 100, 0));
            scene->add_effect<FunkyLine>(10, 3, color565(255, 200, 100));
            scene->add_effect<FunkyLine>(15, 3, color565(255, 255, 200));
            scene->add_effect<FunkyLine>(20, 3, color565(255, 255, 255));
            scene->add_effect<FlyingText>("*", 20, 10, -2, -1, Colors::RED);
            scene->add_effect<FlyingText>("+", 100, 20, 1, -2, Colors::GREEN);
            scene->add_effect<FlyingText>("o", 80, 24, 2, -2, Colors::CYAN);
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_CENTER, 0, 0, scene->color("Clock Color", Colors::BLUE), scene->font("Clock Font", NORMAL_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<Circle>();
            scene->add_effect<Circle>(80, 20, 12, Colors::BLUE);
            scene->add_effect<ScrollText>(
                "\x20\x21\x22\x23\x24\x25\x26\x27\x28\x29\x2A\x2B\x2C\x2D\x2E\x2F"
                "\x30\x31\x32\x33\x34\x35\x36\x37\x38\x39\x3A\x3B\x3C\x3D\x3E\x3F"
                "\x40\x41\x42\x43\x44\x45\x46\x47\x48\x49\x4A\x4B\x4C\x4D\x4E\x4F"
                "\x50\x51\x52\x53\x54\x55\x56\x57\x58\x59\x5A\x5B\x5C\x5D\x5E\x5F"
                "\x60\x61\x62\x63\x64\x65\x66\x67\x68\x69\x6A\x6B\x6C\x6D\x6E\x6F"
                "\x70\x71\x72\x73\x74\x75\x76\x77\x78\x79\x7A\x7B\x7C\x7D\x7E\x7F"
                "\x80\x81    ",
                22, -5, scene->color("Scroll Color", Colors::RED), scene->font("Scroll Font", TINY_WIDE_FONT));
            break;

        case SceneId::NormalDays:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<ScrollText>(scene->text("Scroll Text", DEFAULT_SCROLL), YPOS_BOTTOM, -10, scene->color("Scroll Color", Colors::RED), scene->font("Scroll Font", TINY_WIDE_FONT));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_CENTER, 0, 0, scene->color("Clock Color", Colors::BLUE), scene->font("Clock Font", NORMAL_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<WeatherIcon>(XPOS_CENTER - 14, 0);
            scene->add_effect<WeatherTemp>(XPOS_CENTER + 14, 5, scene->color("Weather Color", Colors::CYAN));
            break;

        case SceneId::SnowyDay:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<ScrollText>(scene->text("Scroll Text", DEFAULT_SCROLL), YPOS_CENTER, -10, scene->color("Scroll Color", Colors::RED), scene->font("Scroll Font", TINY_WIDE_FONT));
            scene->add_effect<SnowScape>(static_cast<uint8_t>(scene->number("Snow Flakes", 50, 0, 200)), static_cast<int16_t>(scene->number("Snow Height", 10, 1, 31)));
            scene->add_effect<MoonCycle>(0, 0);
            scene->add_effect<WeatherIcon>(XPOS_RIGHT - 28, 0);
            scene->add_effect<WeatherTemp>(XPOS_RIGHT, 5, scene->color("Weather Color", Colors::CYAN));
            break;

        case SceneId::Aquatic:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_CENTER, 0, 0, scene->color("Clock Color", Colors::ORANGE), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<BubblesInt>(static_cast<uint8_t>(scene->number("Bubbles", 16, 1, 100)), scene->color("Bubble Color", color565(64, 128, 255)));
            break;

        case SceneId::ValentinesDay:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<Hearts>(static_cast<uint8_t>(scene->number("Hearts", 16, 1, 100)), scene->color("Heart Color", color565(255, 15, 31)));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_1_QUART, 0, 0, scene->color("Clock Color", Colors::PURPLE), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<ScrollText>(scene->text("Scroll Text", DEFAULT_SCROLL), YPOS_3_QUART, -10, scene->color("Scroll Color", Colors::RED), scene->font("Scroll Font", TINY_WIDE_FONT));
            break;

        case SceneId::StPatricksDay: {
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            const uint16_t shamrock_col1 = scene->color("Shamrock Color 1", color565(30, 220, 70));
            const uint16_t shamrock_col2 = scene->color("Shamrock Color 2", Colors::GREEN);
            scene->add_effect<SDFEffect>(SDF_SHAMROCK, shamrock_col1, 64, YPOS_1_QUART, 0.35f, 45.0f, -2.4f, -7, 5, 1.0f);
            scene->add_effect<SDFEffect>(SDF_SHAMROCK, shamrock_col1, 140, YPOS_CENTER, 0.38f, 135.0f, -1.9f, -11, -3, 1.0f);
            scene->add_effect<SDFEffect>(SDF_SHAMROCK, shamrock_col1, 170, YPOS_1_QUART, 0.42f, 200.0f, 2.2f, 8, -5, 1.0f);
            scene->add_effect<FlyingText>(scene->text("Message", "Happy St. Patrick's Day"), XPOS_CENTER, YPOS_1_QUART, 0, 0, scene->color("Message Color", Colors::YELLOW), scene->font("Message Font", TINY_WIDE_FONT));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_3_QUART, 0, 0, scene->color("Clock Color", Colors::WHITE), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<SDFEffect>(SDF_SHAMROCK, shamrock_col2, 24, YPOS_CENTER, 0.45f, 0.0f, 1.8f, 9, 4, 1.0f);
            scene->add_effect<SDFEffect>(SDF_SHAMROCK, shamrock_col2, 100, YPOS_3_QUART, 0.50f, 90.0f, 1.4f, 6, -6, 1.0f);
            break;
        }

        case SceneId::Easter:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<FlyingPng>("/bitmaps/bunny.png", 0, YPOS_BOTTOM - 2, 14, 0, true, false, true);
            for (int16_t lx = 2; lx < display.width(); lx += 22) {
                scene->add_effect<FlyingPng>("/bitmaps/daffodil.png", lx, YPOS_BOTTOM);
            }
            scene->add_effect<FlyingPng>("/bitmaps/egg1.png", 20, YPOS_1_QUART, 10, 6);
            scene->add_effect<FlyingPng>("/bitmaps/egg2.png", 90, YPOS_CENTER, -12, 5);
            scene->add_effect<FlyingPng>("/bitmaps/egg3.png", 150, YPOS_3_QUART, 8, -7);
            scene->add_effect<FlyingText>(scene->text("Message", "Happy Easter"), XPOS_CENTER, 1, 0, 0, scene->color("Message Color", Colors::YELLOW), scene->font("Message Font", TINY_WIDE_FONT));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_1_THIRD, 0, 0, scene->color("Clock Color", Colors::GREEN), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            break;

        case SceneId::Object3DEffect: {
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            const uint8_t shape_idx = scene->select("Shape", 0, { "Cube", "Pyramid", "Octahedron", "Diamond", "Icosahedron", "Torus" });
            const float size      = static_cast<float>(scene->number("Size", 8, 4, 14));
            const bool  show_box  = (scene->select("Show 3D Box", 1, { "No", "Yes" }) == 1);
            const bool  wireframe = (scene->select("Wireframe", 0, { "No", "Yes" }) == 1);
            scene->add_effect<Stars>(25);
            scene->add_effect<Object3D>(size, wireframe, static_cast<MeshShape>(shape_idx), show_box);
            break;
        }

        case SceneId::ChristmasDays: {
            const int xmas_year = (current_time.tm_mon == 11 && current_time.tm_mday >= 25) ? (current_year + 1) : current_year;
            const String xmas_target = String(xmas_year) + "-12-24 00:00:00";
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<SnowScape>(static_cast<uint8_t>(scene->number("Snow Flakes", 20, 0, 200)), static_cast<int16_t>(scene->number("Snow Height", 8, 1, 31)));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_1_QUART, 0, 0, scene->color("Clock Color", Colors::BLUE), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_3_QUART, 0, 0, scene->color("Countdown Color", Colors::RED), scene->font("Countdown Font", TINY_WIDE_FONT), "dd days till christmas", xmas_target, "Merry Christmas!");
            break;
        }

        case SceneId::ChristmasEve:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<SnowScape>(static_cast<uint8_t>(scene->number("Snow Flakes", 20, 0, 200)), static_cast<int16_t>(scene->number("Snow Height", 8, 1, 31)));
            scene->add_effect<FlyingPng>("/bitmaps/christmastree.png", XPOS_CENTER, 0);
            scene->add_effect<Present>(-20, 5, 5, Colors::GREEN, Colors::RED);
            scene->add_effect<Present>(-10, 7, 3, Colors::CYAN, Colors::RED);
            scene->add_effect<Present>(-15, 7, 5, Colors::WHITE, Colors::YELLOW);
            scene->add_effect<Present>(-35, 11, 9, Colors::PURPLE, Colors::GREEN);
            scene->add_effect<FlyingPng>("/bitmaps/santa_sleigh.png", -64, 1, 14, 0, true, false, true);
            scene->add_effect<FlyingText>(scene->text("Message", "Merry Christmas"), 0, 0, 1, 1, scene->color("Message Color", Colors::RED), scene->font("Message Font", NORMAL_FONT));
            break;

        case SceneId::JanuaryDays:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<Stars>(30);
            scene->add_effect<ShootingStar>(-1000);
            scene->add_effect<SnowScape>(static_cast<uint8_t>(scene->number("Snow Flakes", 20, 0, 200)), static_cast<int16_t>(scene->number("Snow Height", 4, 1, 31)));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_CENTER, 0, 0, scene->color("Clock Color", Colors::BLUE), scene->font("Clock Font", NORMAL_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<ScrollText>(scene->text("Scroll Text", DEFAULT_SCROLL), YPOS_3_QUART, -10, scene->color("Scroll Color", Colors::RED), scene->font("Scroll Font", TINY_WIDE_FONT));
            scene->add_effect<FlyingPng>("/bitmaps/ufo.png", XPOS_CENTER, YPOS_1_QUART, 8, 0);
            break;

        case SceneId::Halloween:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, 27, 0, 0, scene->color("Clock Color", Colors::RED), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<ScrollText>(scene->text("Scroll Text", "!!!HAPPY HALLOWEEN!!! --- \x81\x81\x81 --- "), YPOS_CENTER, -10, scene->color("Scroll Color", Colors::ORANGE), scene->font("Scroll Font", TINY_WIDE_FONT));
            scene->add_effect<FlyingPng>("/bitmaps/pumpkin.png", XPOS_CENTER, YPOS_CENTER, 16, 8);
            scene->add_effect<FlyingPng>("/bitmaps/pumpkin.png", 100, YPOS_CENTER, -15, -7);
            scene->add_effect<FlyingPng>("/bitmaps/ghost.png", XPOS_CENTER, YPOS_CENTER, 26, 1);
            scene->add_effect<Blood>();
            break;

        case SceneId::Autumn:
            scene->add_effect<FlyingPng>("/bitmaps/autumn_bg.png", 0, 0, 0, 0, false, false);
            scene->add_effect<WindDebris>(
                static_cast<uint8_t>(scene->number("Wind Debris", 35, 0, 80)),
                static_cast<uint8_t>(scene->number("Wind Speed", 5, 1, 15))
            );
            scene->add_effect<SDFEffect>(SDF_LEAF, color565(220,  30, 15),  18,  2, 0.36f,  15.0f,  2.1f,  8,  4, 0, true);
            scene->add_effect<SDFEffect>(SDF_LEAF, color565(255, 100, 10),  52,  8, 0.42f,  80.0f, -1.7f,  6,  5, 0, true);
            scene->add_effect<SDFEffect>(SDF_LEAF, color565(255, 200, 20),  92,  4, 0.34f, 140.0f,  2.6f, 10,  3, 0, true);
            scene->add_effect<SDFEffect>(SDF_LEAF, color565(235, 140, 15), 130, 12, 0.40f, 210.0f, -2.0f,  7,  6, 0, true);
            scene->add_effect<SDFEffect>(SDF_LEAF, color565(180,  45, 20), 165,  6, 0.38f, 300.0f,  1.5f,  9,  4, 0, true);
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, 2, 0, 0, scene->color("Clock Color", color565(255, 225, 160)), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            break;

        case SceneId::IciclesScene:
            scene->add_effect<ClearScreen>(scene->color("Background Color", color565(0, 4, 16)));
            scene->add_effect<Stars>(20);
            scene->add_effect<SnowScape>(static_cast<uint8_t>(scene->number("Snow Flakes", 25, 0, 200)), static_cast<int16_t>(scene->number("Snow Height", 6, 1, 20)));
            scene->add_effect<Icicles>(
                static_cast<uint8_t>(scene->number("Icicle Length", 14, 4, 24)),
                scene->color("Ice Color", color565(80, 185, 255)),
                static_cast<uint8_t>(scene->number("Glint Speed", 6, 1, 20))
            );
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_CENTER + 2, 0, 0, scene->color("Clock Color", Colors::WHITE), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            break;

        case SceneId::WarpSpaceScene:
            scene->add_effect<WarpSpace>(
                static_cast<uint8_t>(scene->number("Star Count", 130, 20, 220)),
                static_cast<uint8_t>(scene->number("Warp Speed", 6, 1, 20)),
                scene->select("Auto Warp Surge", 1, { "Constant", "Surge" }) == 1,
                scene->color("Warp Tint", color565(80, 190, 255))
            );
            break;

        case SceneId::VoxelSpaceScene:
            scene->add_effect<VoxelSpace>(
                scene->select("Terrain Theme", 0, { "Alpine Sunset", "Mars Canyon", "Arctic Ice" }),
                static_cast<uint8_t>(scene->number("Fly Speed", 5, 1, 15))
            );
            break;

        case SceneId::AuroraScene:
            scene->add_effect<Aurora>(
                scene->select("Palette", 0, { "Emerald / Violet", "Arctic Cyan", "Solar Crimson" }),
                static_cast<uint8_t>(scene->number("Aurora Speed", 5, 1, 15))
            );
            break;

        case SceneId::SnowCrystals: {
            scene->add_effect<ClearScreen>(scene->color("Background Color", color565(0, 6, 20)));
            scene->add_effect<WindDebris>(
                static_cast<uint8_t>(scene->number("Wind Debris", 40, 0, 80)),
                static_cast<uint8_t>(scene->number("Wind Speed", 4, 1, 15)),
                1
            );
            const float outline = static_cast<float>(scene->number("Outline (x0.1px)", 5, 0, 20)) * 0.1f;
            scene->add_effect<SDFEffect>(SDF_SNOWFLAKE1, color565(235, 248, 255),  18,  5, 0.48f,  10.0f,  1.4f,  6,  3, outline, true);
            scene->add_effect<SDFEffect>(SDF_SNOWFLAKE2, color565(120, 215, 255),  56, 18, 0.34f,  45.0f, -1.8f,  8,  2, outline, true);
            scene->add_effect<SDFEffect>(SDF_SNOWFLAKE3, color565(255, 255, 255),  96,  8, 0.54f,  90.0f,  1.1f,  5,  4, outline, true);
            scene->add_effect<SDFEffect>(SDF_SNOWFLAKE4, color565(175, 205, 255), 138, 22, 0.38f, 150.0f, -1.5f,  7,  3, outline, true);
            scene->add_effect<SDFEffect>(SDF_SNOWFLAKE5, color565(150, 240, 255), 174, 12, 0.30f, 220.0f,  2.1f,  9,  2, outline, true);
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, 2, 0, 0, scene->color("Clock Color", Colors::WHITE), scene->font("Clock Font", TINY_WIDE_FONT), "yyyy-mm-dd hh:mm:ss");
            scene->add_effect<ScrollText>(scene->text("Scroll Text", DEFAULT_SCROLL), YPOS_BOTTOM, -10, scene->color("Scroll Color", Colors::ORANGE), scene->font("Scroll Font", TINY_WIDE_FONT));
            break;
        }

        case SceneId::Birthday: {
            const int age = current_year - scene->number("Birth Year", 2016, 1900, 2100);
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<SnowScape>(static_cast<uint8_t>(scene->number("Snow Flakes", 20, 0, 200)), static_cast<int16_t>(scene->number("Snow Height", 8, 1, 31)));
            scene->add_effect<Present>(-20, 5, 5, Colors::GREEN, Colors::RED);
            scene->add_effect<Present>(-10, 7, 3, Colors::CYAN, Colors::RED);
            scene->add_effect<Present>(-15, 7, 5, Colors::WHITE, Colors::YELLOW);
            scene->add_effect<Present>(-35, 11, 9, Colors::PURPLE, Colors::GREEN);
            scene->add_effect<FlyingText>(scene->text("Message", "Happy birthday"), 20, 10, -2, -1, scene->color("Message Color", Colors::RED), scene->font("Message Font", NORMAL_FONT));
            scene->add_effect<FlyingText>(scene->text("Name", "<name>"), 0, 0, 1, 1, scene->color("Name Color", Colors::BLUE), scene->font("Name Font", NORMAL_FONT));
            scene->add_effect<FlyingText>(String(age) + " \x86r", 64, 16, -1, 1, scene->color("Age Color", Colors::CYAN), scene->font("Age Font", NORMAL_FONT));
            break;
        }

        case SceneId::NewYearsDay:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<Stars>();
            scene->add_effect<FireWorks>();
            scene->add_effect<FlyingText>(scene->text("Message", "Happy New Year"), XPOS_CENTER, YPOS_1_QUART, 0, 0, scene->color("Message Color", Colors::BLUE), scene->font("Message Font", NORMAL_FONT));
            scene->add_effect<FlyingText>(String(current_year), XPOS_CENTER, YPOS_CENTER, 0, 0, scene->color("Year Color", Colors::WHITE), scene->font("Year Font", NORMAL_FONT));
            scene->add_effect<ShowTime>(current_time, XPOS_CENTER, YPOS_3_QUART, 0, 0, scene->color("Clock Color", Colors::CYAN), scene->font("Clock Font", NORMAL_FONT));
            break;

        case SceneId::NewYearsMidnight:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<Stars>();
            scene->add_effect<FlyingPng>("/bitmaps/champagne.png", XPOS_CENTER, YPOS_CENTER);
            scene->add_effect<FireWorks>(-200);
            scene->add_effect<FireWorks>(-200);
            scene->add_effect<FireWorks>(-200);
            scene->add_effect<FlyingText>(scene->text("Message", "Happy New Year"), XPOS_CENTER, YPOS_1_THIRD, 0, 0, scene->color("Message Color", Colors::BLUE), scene->font("Message Font", NORMAL_FONT));
            scene->add_effect<FlyingText>(String(current_year), XPOS_CENTER, YPOS_2_THIRD, 0, 0, scene->color("Year Color", Colors::WHITE), scene->font("Year Font", NORMAL_FONT));
            break;

        case SceneId::BorderTest: {
            const uint8_t pattern_idx = scene->select("Border Type", static_cast<uint8_t>(BorderPattern::Solid), {
                "Solid", "Dashed", "Chase", "Twinkle", "Rainbow"
            });
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<Border>(static_cast<uint8_t>(scene->number("Thickness", 2, 1, 8)), scene->color("Border Color 1", Colors::RED), scene->color("Border Color 2", Colors::YELLOW), static_cast<BorderPattern>(pattern_idx), static_cast<uint8_t>(scene->number("Stripe Length", 4, 1, 32)), static_cast<int8_t>(scene->number("Speed", 2, -16, 16)));
            scene->add_effect<FlyingText>(scene->text("Label Text", "Border Test"), XPOS_CENTER, YPOS_CENTER, 0, 0, scene->color("Text Color", Colors::WHITE), scene->font("Text Font", TINY_WIDE_FONT));
            break;
        }

        case SceneId::ScrollerTest:
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            scene->add_effect<ScrollText>(scene->text("Scroll Text", DEFAULT_SCROLL), YPOS_CENTER, static_cast<int16_t>(scene->number("Scroll Speed", -10, -50, 50)), scene->color("Scroll Color", Colors::GREY), scene->font("Scroll Font", SPACE_GROTESK_32_FONT));
            break;

        case SceneId::TestAnimatedPng:
            scene->add_effect<ClearScreen>(scene->color("Background Color", color565(0, 14, 28)));
            scene->add_effect<FlyingPng>("/bitmaps/koi.png", XPOS_CENTER, YPOS_2_THIRD, 9, -3, true, false, true);
            scene->add_effect<FlyingPng>("/bitmaps/koi.png", XPOS_CENTER, YPOS_CENTER, 7, 1, true, false, true);
            scene->add_effect<FlyingPng>("/bitmaps/koi.png", XPOS_1_QUART, YPOS_1_THIRD, 8, 2, true, false, true);
            scene->add_effect<BubblesInt>(static_cast<uint8_t>(scene->number("Bubbles", 8, 1, 50)), scene->color("Bubble Color", color565(64, 128, 255)));
            break;

        case SceneId::SDFTest: {
            scene->add_effect<ClearScreen>(scene->color("Background Color", Colors::BLACK));
            static constexpr const SdfAtlas* SDF_ATLASES[] = {&SDF_STAR, &SDF_SHAMROCK, &SDF_DIAMOND, &SDF_HEART, &SDF_LEAF};
            const uint8_t atlas_idx = scene->select("Atlas", 0, {
                "Star", "Shamrock", "Diamond", "Heart", "Leaf"
            });
            const SdfAtlas& atlas = *SDF_ATLASES[atlas_idx < 5 ? atlas_idx : 0];
            const float scale = static_cast<float>(scene->number("Scale (%)", 100, 25, 200)) / 100.0f;
            const float spin = static_cast<float>(scene->number("Spin Speed", 2, -15, 15));
            const float outline = static_cast<float>(scene->number("Outline (x0.5px)", 3, 0, 12)) * 0.5f;
            scene->add_effect<SDFEffect>(atlas, scene->color("Color Selected", Colors::YELLOW), XPOS_CENTER, YPOS_CENTER, scale, 0.0f, spin, 0, 0, outline);
            scene->add_effect<SDFEffect>(SDF_STAR, scene->color("Color Star", Colors::YELLOW), XPOS_1_QUART, YPOS_CENTER, scale, 0.0f, spin, 7, 3, outline);
            scene->add_effect<SDFEffect>(SDF_HEART, scene->color("Color Heart", Colors::RED), XPOS_3_QUART, YPOS_CENTER, scale, 0.0f, spin, -9, -3, outline);
            scene->add_effect<SDFEffect>(SDF_SHAMROCK, scene->color("Color Shamrock", Colors::GREEN), XPOS_CENTER, YPOS_CENTER, scale, 0.0f, spin, -5, 5, outline);
            break;
        }

        case SceneId::None:
        default:
            break;
    }

    return scene;
}

} // namespace

namespace Scenes {

void render(
    SceneId id,
    Adafruit_GFX& display,
    tm& current_time,
    const std::vector<std::pair<String, String>>* scoped_params)
{
    static std::vector<std::pair<String, String>> active_scoped_params;
    const bool scoped_changed = (scoped_params != nullptr)
        ? (*scoped_params != active_scoped_params)
        : !active_scoped_params.empty();

    if (!s_active_scene || id != s_active_scene_id || scoped_changed || WebUi::consumeSceneDirty()) {
        s_active_scene.reset(); // Release existing scene's RAM before allocating the next
        active_scoped_params = scoped_params ? *scoped_params : std::vector<std::pair<String, String>>{};
        s_active_scene    = createScene(id, display, current_time, scoped_params);
        s_active_scene_id = id;
        SceneParams::publishActive(id, s_active_scene->params());
    }
    s_active_scene->render();
}

} // namespace Scenes
