#include "Pad.h"
#include "Rect.h"
#include "common.h"
#include "Font.h"
#include "Pools.h"
#include "Radar.h"
#include "Sprite2d.h"
#include "Touch.h"
#include "gui/gui.h"
#include "Vehicle.h"
#include "PlayerPed.h"
#include "Streaming.h"
#include "FileLoader.h"
#include "FileMgr.h"
#include "Camera.h"
#ifdef ANDROID
#include <android/log.h>
#ifdef LIBRW_EGL
#include <SDL.h>
#endif
#endif
#include <cmath>
#include <cstdlib>

class CPlayerPed;
class CVehicle;
CPlayerPed *FindPlayerPed(void);
CVehicle *FindPlayerVehicle(void);

static inline unsigned int
PackTouchColor(const CRGBA &c)
{
    return (unsigned int)c.r | ((unsigned int)c.g << 8) | ((unsigned int)c.b << 16) | ((unsigned int)c.a << 24);
}

static void
DrawTouchCircle(float cx, float cy, float radius, const CRGBA &fill, const CRGBA &outline)
{
    ImGuiIntegration_TouchCircle(cx, cy, radius, PackTouchColor(fill), PackTouchColor(outline));
}

static void
DrawTouchLabel(float cx, float cy, const char *text, const CRGBA &color, float scale)
{
    ImGuiIntegration_TouchText(cx, cy, scale * 44.0f, text, PackTouchColor(color));
}

static bool gTouchUiSpritesLoaded = false;
static CSprite2d gTouchJoyBaseSprite;
static CSprite2d gTouchJoyKnobSprite;
static CSprite2d gTouchExitSprite;
static CSprite2d gTouchBikeSprite;
static CSprite2d gTouchBoatSprite;
static CSprite2d gTouchChopperSprite;
static CSprite2d gTouchPlaneSprite;
static CSprite2d gTouchTrainSprite;
static CSprite2d gTouchArrowSprite;
static CSprite2d gTouchFightSprite;
static CSprite2d gTouchSprintSprite;
static CSprite2d gTouchLeftSprite;
static CSprite2d gTouchRightSprite;
static CSprite2d gTouchBrakeSprite;
static CSprite2d gTouchAccelSprite;
static CSprite2d gTouchHornSprite;
static CSprite2d gTouchCameraSprite;
static CSprite2d gTouchHandbrakeSprite;
static CSprite2d gTouchPassengerSprite;

enum TouchLayoutId {
    TOUCH_LAYOUT_ENTER_CAR,
    TOUCH_LAYOUT_ATTACK,
    TOUCH_LAYOUT_SPRINT,
    TOUCH_LAYOUT_HORN,
    TOUCH_LAYOUT_CAMERA,
    TOUCH_LAYOUT_HANDBRAKE,
    TOUCH_LAYOUT_BRAKE,
    TOUCH_LAYOUT_ACCELERATE,
    TOUCH_LAYOUT_STEER_LEFT,
    TOUCH_LAYOUT_STEER_RIGHT,
    TOUCH_LAYOUT_PED_MOVE,
    TOUCH_LAYOUT_THUMB_CIRCLE,
    TOUCH_LAYOUT_RADAR,
    TOUCH_LAYOUT_ENTER_PASSENGER,
    TOUCH_LAYOUT_COUNT
};

struct TouchLayoutPosition {
    float x;
    float y;
    float width;
    float height;
    bool valid;
};

static TouchLayoutPosition gTouchLayout[TOUCH_LAYOUT_COUNT];
static const char *gTouchLayoutNames[TOUCH_LAYOUT_COUNT] = {
        "WIDGET_POSITION_ENTER_CAR",
        "WIDGET_POSITION_TARGETING_AND_ATTACK",
        "WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM",
        "WIDGET_POSITION_HORN",
        "WIDGET_POSITION_CAM_TOGGLE",
        "WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT",
        "WIDGET_POSITION_BRAKE",
        "WIDGET_POSITION_ACCELERATE",
        "WIDGET_POSITION_VEHICLE_STEER_LEFT",
        "WIDGET_POSITION_VEHICLE_STEER_RIGHT",
        "WIDGET_POSITION_PED_MOVE",
        "WIDGET_POSITION_THUMB_CIRCLE",
        "WIDGET_POSITION_RADAR",
        "WIDGET_POSITION_ENTER_PASSENGER"
};

static float
TouchLayoutScale(const char *name, bool ultrawide)
{
    if(strcmp(name, "SCALE_LARGEST_PHONE") == 0) return ultrawide ? 35.7f : 42.0f;
    if(strcmp(name, "SCALE_LARGEST") == 0) return ultrawide ? 30.6f : 36.0f;
    if(strcmp(name, "SCALE_LARGER") == 0) return ultrawide ? 27.2f : 32.0f;
    if(strcmp(name, "SCALE_LARGE") == 0) return ultrawide ? 24.65f : 29.0f;
    if(strcmp(name, "SCALE_MEDIUM") == 0) return ultrawide ? 20.4f : 24.0f;
    if(strcmp(name, "SCALE_SMALL") == 0) return ultrawide ? 14.45f : 17.0f;
    if(strcmp(name, "SCALE_SMALLER") == 0) return ultrawide ? 11.9f : 14.0f;
    if(strcmp(name, "SCALE_SMALLEST") == 0) return ultrawide ? 9.775f : 11.5f;
    return 0.0f;
}

struct TouchScreenInfo {
    bool valid;
    int width, height;
    bool tablet;
    float diagonalInches;
    float radarScale;
};
static TouchScreenInfo gScreenInfo = {};

static void
UpdateTouchScreenInfo(bool force = false)
{
    const int w = (int)SCREEN_WIDTH;
    const int h = (int)SCREEN_HEIGHT;
    if(!force && gScreenInfo.valid && gScreenInfo.width == w && gScreenInfo.height == h)
        return;

    gScreenInfo.valid = true;
    gScreenInfo.width = w;
    gScreenInfo.height = h;
    gScreenInfo.tablet = false;
    gScreenInfo.diagonalInches = 0.0f;
    gScreenInfo.radarScale = 1.0f;

#ifdef ANDROID
    bool known = false;
#ifdef LIBRW_EGL
    float density = 0.0f, densityDpi = 0.0f;
    if(AndroidGetDisplayDensity(&density, &densityDpi) && density > 0.0f && densityDpi > 0.0f){
        const float smallestWidthDp = (float)Min(w, h) / density;
        gScreenInfo.tablet = smallestWidthDp >= 600.0f;
        gScreenInfo.diagonalInches = std::sqrt((float)w * w + (float)h * h) / densityDpi;
        known = true;
        __android_log_print(ANDROID_LOG_INFO, "REVC",
                            "Touch: screen %dx%d density %.2f dpi %.0f smallestWidth %.0fdp -> %s",
                            w, h, density, densityDpi, smallestWidthDp, gScreenInfo.tablet ? "TABLET" : "PHONE");
    }
#endif
    if(!known){
        float dpi = 0.0f;
        if(SDL_GetDisplayDPI(0, &dpi, nil, nil) == 0 && dpi > 0.0f){
            gScreenInfo.diagonalInches = std::sqrt((float)w * w + (float)h * h) / dpi;
            gScreenInfo.tablet = gScreenInfo.diagonalInches >= 7.0f;
            __android_log_print(ANDROID_LOG_INFO, "REVC", "Touch: screen %dx%d dpi %.0f (%.1f in) -> %s",
                                w, h, dpi, gScreenInfo.diagonalInches, gScreenInfo.tablet ? "TABLET" : "PHONE");
        }
    }

    if(gScreenInfo.tablet)
        gScreenInfo.radarScale = Min(1.45f, Max(1.0f, gScreenInfo.diagonalInches / 7.0f));
#endif
}

static bool
IsTabletScreen(void)
{
    UpdateTouchScreenInfo();
    return gScreenInfo.tablet;
}

static const char *
SelectTouchLayoutFile(void)
{
    float width = SCREEN_WIDTH;
    float height = SCREEN_HEIGHT;
    float aspect = width / Max(height, 1.0f);
    bool tablet = IsTabletScreen();

    if(!tablet){
        if(Abs(width - 1280.0f) < 2.0f && Abs(height - 720.0f) < 2.0f)
            return "360Default1280x720.cfg";
        if(Abs(width - 960.0f) < 2.0f && Abs(height - 720.0f) < 2.0f)
            return "360Default960x720.cfg";
    }
    if(aspect < 1.45f)
        return "TouchDefaultTablet4x3.cfg";

    if(aspect < 1.7f)
        return tablet ? "TouchDefaultTabletWidescreen.cfg" : "TouchDefaultPhone3x2.cfg";
    return tablet ? "TouchDefaultTabletWidescreen.cfg" : "TouchDefaultPhoneWidescreen.cfg";
}

static bool
LoadTouchLayout(void)
{
    for(int i = 0; i < TOUCH_LAYOUT_COUNT; i++)
        gTouchLayout[i].valid = false;

    UpdateTouchScreenInfo(true);
    const char *layoutFile = SelectTouchLayoutFile();
#ifdef ANDROID
    __android_log_print(ANDROID_LOG_INFO, "REVC", "Touch: using layout %s (%dx%d)",
                        layoutFile, (int)SCREEN_WIDTH, (int)SCREEN_HEIGHT);
#endif
    CFileMgr::SetDir("data");
    int file = CFileMgr::OpenFile(layoutFile, "r");
    if(file <= 0){
        CFileMgr::SetDir("");
        return false;
    }

    bool ultrawide = SCREEN_WIDTH / Max(SCREEN_HEIGHT, 1.0f) > 1.9f;
    for(char *line = CFileLoader::LoadLine(file); line; line = CFileLoader::LoadLine(file)){
        if(strncmp(line, "PositionAndScale", 16) != 0)
            continue;

        char *comment = strchr(line, ';');
        if(comment == nil)
            continue;
        char name[64];
        if(sscanf(comment + 1, "%63s", name) != 1)
            continue;

        int id = -1;
        for(int i = 0; i < TOUCH_LAYOUT_COUNT; i++)
            if(strcmp(name, gTouchLayoutNames[i]) == 0){
                id = i;
                break;
            }
        if(id < 0)
            continue;

        *comment = '\0';
        char command[32];
        char scaleName[32];
        float x, y, width, height;
        if(sscanf(line, "%31s %f %f %f %f", command, &x, &y, &width, &height) != 5){
            if(sscanf(line, "%31s %f %f %31s", command, &x, &y, scaleName) != 4)
                continue;
            width = 2.0f * TouchLayoutScale(scaleName, ultrawide);
            height = width;
        }
        if(strcmp(command, "PositionAndScale") != 0 || width <= 0.0f || height <= 0.0f)
            continue;

        gTouchLayout[id] = { x, y, width, height, true };
    }

    CFileMgr::CloseFile(file);
    CFileMgr::SetDir("");
    return true;
}

static void
GetTouchLayoutRect(TouchLayoutId id, float defaultX, float defaultY, float defaultWidth, float defaultHeight,
                   float &x1, float &y1, float &x2, float &y2)
{
    const TouchLayoutPosition &position = gTouchLayout[id];
    if(position.valid){
        float centerX = position.x / 640.0f;
        float centerY = position.y / 448.0f;
        float width = position.width / 640.0f;
        float height = position.height / 448.0f;
        x1 = centerX - width * 0.5f;
        y1 = centerY - height * 0.5f;
        x2 = centerX + width * 0.5f;
        y2 = centerY + height * 0.5f;
        return;
    }

    x1 = defaultX - defaultWidth * 0.5f;
    y1 = defaultY - defaultHeight * 0.5f;
    x2 = defaultX + defaultWidth * 0.5f;
    y2 = defaultY + defaultHeight * 0.5f;
}

static void
LoadTouchSprite(CSprite2d &sprite, const char *relativePath)
{
    sprite.SetTexture(relativePath);
}

static void
EnsureTouchUiSpritesLoaded(void)
{
    if (gTouchUiSpritesLoaded)
        return;

    LoadTouchSprite(gTouchJoyBaseSprite, "mobileui/hud_circle");
    LoadTouchSprite(gTouchJoyKnobSprite, "mobileui/hud_analognub");
    LoadTouchSprite(gTouchExitSprite, "mobileui/hud_car");
    LoadTouchSprite(gTouchBikeSprite, "mobileui/hud_bike");
    LoadTouchSprite(gTouchBoatSprite, "mobileui/hud_boat");
    LoadTouchSprite(gTouchChopperSprite, "mobileui/hud_chopper");
    LoadTouchSprite(gTouchPlaneSprite, "mobileui/hud_plane");
    LoadTouchSprite(gTouchTrainSprite, "mobileui/hud_train");
    LoadTouchSprite(gTouchArrowSprite, "mobileui/hud_arrow");
    LoadTouchSprite(gTouchFightSprite, "mobileui/punch");
    LoadTouchSprite(gTouchSprintSprite, "mobileui/sprint");
    LoadTouchSprite(gTouchLeftSprite, "mobileui/hud_left");
    LoadTouchSprite(gTouchRightSprite, "mobileui/hud_right");
    LoadTouchSprite(gTouchBrakeSprite, "mobileui/brake");
    LoadTouchSprite(gTouchAccelSprite, "mobileui/accelerate");
    LoadTouchSprite(gTouchHornSprite, "mobileui/horn");
    LoadTouchSprite(gTouchCameraSprite, "mobileui/cam-toggle");
    LoadTouchSprite(gTouchHandbrakeSprite, "mobileui/handbrake");
    LoadTouchSprite(gTouchPassengerSprite, "mobileui/hud_passenger");
    gTouchUiSpritesLoaded = true;
}

static bool
HasTouchSprite(const CSprite2d &sprite)
{
    return sprite.m_pTexture != nil;
}

static void
DrawTouchSprite(CSprite2d &sprite, const CRect &rect, const CRGBA &color)
{
    if (!HasTouchSprite(sprite))
        return;
    ImGuiIntegration_TouchImage(sprite.m_pTexture,
                                rect.left, rect.top, rect.right, rect.top,
                                rect.right, rect.bottom, rect.left, rect.bottom,
                                PackTouchColor(color));
}

static void
DrawTouchSpriteRotated(CSprite2d &sprite, float cx, float cy, float width, float height,
                       float angle, const CRGBA &color)
{
    if (!HasTouchSprite(sprite))
        return;

    const float halfWidth = width * 0.5f;
    const float halfHeight = height * 0.5f;
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);
    const float left = -halfWidth;
    const float right = halfWidth;
    const float top = -halfHeight;
    const float bottom = halfHeight;

    auto rotateX = [cx, cosine, sine](float x, float y) { return cx + x * cosine - y * sine; };
    auto rotateY = [cy, cosine, sine](float x, float y) { return cy + x * sine + y * cosine; };
    ImGuiIntegration_TouchImage(sprite.m_pTexture,
                                rotateX(left, top), rotateY(left, top),
                                rotateX(right, top), rotateY(right, top),
                                rotateX(right, bottom), rotateY(right, bottom),
                                rotateX(left, bottom), rotateY(left, bottom),
                                PackTouchColor(color));
}

CVehicle *
FindNearestEnterableVehicle(void)
{
    CPlayerPed *player = FindPlayerPed();
    if (player == nil || player->bInVehicle)
        return nil;

    CVehiclePool *vehiclePool = CPools::GetVehiclePool();
    if (vehiclePool == nil)
        return nil;

    CVehicle *nearestVehicle = nil;
    float nearestDistanceSqr = 36.0f;
    const CVector playerPos = player->GetPosition();
    for (int i = vehiclePool->GetSize() - 1; i >= 0; i--) {
        CVehicle *vehicle = vehiclePool->GetSlot(i);
        if (vehicle == nil || !vehicle->CanPedEnterCar())
            continue;

        const float distanceSqr = (vehicle->GetPosition() - playerPos).MagnitudeSqr2D();
        if (distanceSqr >= nearestDistanceSqr)
            continue;

        nearestVehicle = vehicle;
        nearestDistanceSqr = distanceSqr;
    }

    return nearestVehicle;
}

static float
AndroidRadarTouchLeft(void)
{
#ifdef ANDROID
    float left, top, width, height;
    GetAndroidRadarRect(left, top, width, height);
    return Max(0.0f, (left - SCREEN_SCALE_X(6.0f)) / SCREEN_WIDTH);
#else
    return Max(0.0f, (SCREEN_SCALE_X(RADAR_LEFT) - SCREEN_SCALE_X(6.0f)) / SCREEN_WIDTH);
#endif
}

static float
AndroidRadarTouchTop(void)
{
#ifdef ANDROID
    float left, top, width, height;
    GetAndroidRadarRect(left, top, width, height);
    return Max(0.0f, (top - SCREEN_SCALE_Y(6.0f)) / SCREEN_HEIGHT);
#else
    return (SCREEN_SCALE_FROM_BOTTOM(RADAR_BOTTOM + RADAR_HEIGHT) - SCREEN_SCALE_Y(6.0f)) / SCREEN_HEIGHT;
#endif
}

static float
AndroidRadarTouchSizeX(void)
{
#ifdef ANDROID
    float left, top, width, height;
    GetAndroidRadarRect(left, top, width, height);
    return (width + SCREEN_SCALE_X(12.0f)) / SCREEN_WIDTH;
#else
    return (SCREEN_SCALE_X(RADAR_WIDTH) + SCREEN_SCALE_X(12.0f)) / SCREEN_WIDTH;
#endif
}

static float
AndroidRadarTouchSizeY(void)
{
#ifdef ANDROID
    float left, top, width, height;
    GetAndroidRadarRect(left, top, width, height);
    return (height + SCREEN_SCALE_Y(12.0f)) / SCREEN_HEIGHT;
#else
    return (SCREEN_SCALE_Y(RADAR_HEIGHT) + SCREEN_SCALE_Y(12.0f)) / SCREEN_HEIGHT;
#endif
}

#ifdef ANDROID
static float
AndroidRadarDeviceScale(void)
{
    UpdateTouchScreenInfo();
    return gScreenInfo.radarScale;
}

void
GetAndroidRadarRect(float &left, float &top, float &width, float &height)
{
    const float scale = AndroidRadarDeviceScale();
    left = SCREEN_SCALE_X(RADAR_LEFT - 12.0f);
    top = SCREEN_SCALE_Y(RADAR_TOP - 10.0f);
    width = SCREEN_SCALE_X(RADAR_WIDTH * scale);
    height = SCREEN_SCALE_Y(RADAR_HEIGHT * scale);
}
#endif

static float
TouchControlWidth(float referenceWidth)
{
    float aspect = SCREEN_WIDTH / SCREEN_HEIGHT;
    float heightFraction = referenceWidth * DEFAULT_ASPECT_RATIO;
    if (aspect > 1.9f)
        heightFraction *= 0.85f;
    return heightFraction / aspect;
}

static bool
IsDrivingTouchMode(void)
{
    CVehicle *vehicle = FindPlayerVehicle();
    return vehicle != nil && vehicle->pDriver == (CPed*)FindPlayerPed();
}

static bool
IsFlyingTouchMode(void)
{
    CVehicle *vehicle = FindPlayerVehicle();
    return vehicle != nil && vehicle->pDriver == (CPed*)FindPlayerPed() &&
        (vehicle->IsRealHeli() || vehicle->IsRealPlane());
}

static bool
IsButtonVisible(BtnType type, CVehicle *enterTarget = nil)
{
    switch (type) {
        case BtnType::WIDGET_POSITION_LOOK:
        case BtnType::WIDGET_POSITION_RADAR:
            return true;
        case BtnType::JOY:
        case BtnType::STICK:
            return !IsDrivingTouchMode() || IsFlyingTouchMode();
        case BtnType::WIDGET_POSITION_VEHICLE_STEER_LEFT:
        case BtnType::WIDGET_POSITION_VEHICLE_STEER_RIGHT:
            return IsDrivingTouchMode() && !IsFlyingTouchMode();
        case BtnType::WIDGET_POSITION_BRAKE:
        case BtnType::WIDGET_POSITION_ACCELERATE:
        case BtnType::WIDGET_POSITION_HORN:
        case BtnType::WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT:
            return IsDrivingTouchMode();
        case BtnType::WIDGET_POSITION_CAM_TOGGLE:
            return IsDrivingTouchMode();
        case BtnType::WIDGET_POSITION_ENTER_CAR:
            return IsDrivingTouchMode() || enterTarget != nil || FindNearestEnterableVehicle() != nil;
        case BtnType::WIDGET_POSITION_ENTER_PASSENGER:
            return !IsDrivingTouchMode() && (enterTarget != nil || FindNearestEnterableVehicle() != nil);
        case BtnType::WIDGET_POSITION_TARGETING_AND_ATTACK:
        case BtnType::WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM:
            return !IsDrivingTouchMode();
        default:
            return true;
    }
}

Btn::Btn(float x1, float y1, float x2, float y2, BtnType type = BtnType::DEFAULT, CRGBA color = CRGBA(255, 255, 255, 255), bool preserveAspect = true)
        :x1(x1), y1(y1), x2(x2), y2(y2), type(type), color(color), preserveAspect(preserveAspect)
{
    updateRect();
}

static const float PASSENGER_ICON_SCALE = 1.15f;

static void
SyncPassengerButton(std::vector<Btn> &buttons)
{
    Btn *enterCar = nullptr, *passenger = nullptr;
    for (Btn &btn : buttons) {
        if (btn.type == BtnType::WIDGET_POSITION_ENTER_CAR) enterCar = &btn;
        else if (btn.type == BtnType::WIDGET_POSITION_ENTER_PASSENGER) passenger = &btn;
    }
    if (enterCar == nullptr || passenger == nullptr)
        return;

    const float w = enterCar->x2 - enterCar->x1;
    const float h = enterCar->y2 - enterCar->y1;
    const float enterW = w;
    const float cy = (enterCar->y1 + enterCar->y2) * 0.5f;
    const float cx = (enterCar->x1 + enterCar->x2) * 0.5f - (enterW * 0.5f + w * 0.5f + enterW * 0.1f);

    passenger->x1 = cx - w * 0.5f;
    passenger->x2 = cx + w * 0.5f;
    passenger->y1 = cy - h * 0.5f;
    passenger->y2 = cy + h * 0.5f;
    passenger->updateRect();
}

void CTouch::Init()
{
    layoutW = (int)SCREEN_WIDTH;
    layoutH = (int)SCREEN_HEIGHT;
    LoadTouchLayout();
    touchButtons.clear();

    stickBtn = nullptr;
    joyBtn = nullptr;

    touchButtons.emplace_back(0.5f, 0.0f, 1.0f, 1.0f, BtnType::WIDGET_POSITION_LOOK, CRGBA(255, 0, 0, 255), false);
    auto addLayoutButton = [this](BtnType type, TouchLayoutId layout, float defaultX, float defaultY,
                                  float defaultWidth, float defaultHeight) {
        float x1, y1, x2, y2;
        GetTouchLayoutRect(layout, defaultX, defaultY, defaultWidth, defaultHeight, x1, y1, x2, y2);
        touchButtons.emplace_back(x1, y1, x2, y2, type, CRGBA(255, 255, 255, 255));
    };

    touchButtons.emplace_back(0.09f, 0.56f, 0.25f, 0.72f, BtnType::JOY, CRGBA(255, 255, 255, 255));
    touchButtons.emplace_back(0.0f, 0.0f, 0.07f, 0.07f, BtnType::STICK, CRGBA(0, 0, 255, 255));
    addLayoutButton(BtnType::WIDGET_POSITION_ENTER_CAR, TOUCH_LAYOUT_ENTER_CAR, 0.95f, 0.475f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_HORN, TOUCH_LAYOUT_HORN, 0.95f, 0.590f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_CAM_TOGGLE, TOUCH_LAYOUT_CAMERA, 0.85f, 0.690f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT, TOUCH_LAYOUT_HANDBRAKE, 0.95f, 0.690f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_BRAKE, TOUCH_LAYOUT_BRAKE, 0.85f, 0.810f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_ACCELERATE, TOUCH_LAYOUT_ACCELERATE, 0.95f, 0.810f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_TARGETING_AND_ATTACK, TOUCH_LAYOUT_ATTACK, 0.95f, 0.675f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM, TOUCH_LAYOUT_SPRINT, 0.95f, 0.830f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_VEHICLE_STEER_LEFT, TOUCH_LAYOUT_STEER_LEFT, 0.09f, 0.900f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_VEHICLE_STEER_RIGHT, TOUCH_LAYOUT_STEER_RIGHT, 0.20f, 0.900f, 0.08f, 0.08f);
    addLayoutButton(BtnType::WIDGET_POSITION_ENTER_PASSENGER, TOUCH_LAYOUT_ENTER_PASSENGER, 0.85f, 0.475f, 0.08f, 0.08f);
    touchButtons.emplace_back(AndroidRadarTouchLeft(), AndroidRadarTouchTop(),
                              AndroidRadarTouchLeft() + AndroidRadarTouchSizeX(), AndroidRadarTouchTop() + AndroidRadarTouchSizeY(),
                              BtnType::WIDGET_POSITION_RADAR, CRGBA(255, 255, 255, 255), false);

    SyncPassengerButton(touchButtons);

    for (Btn& btn : touchButtons) {
        if (btn.type == BtnType::STICK) stickBtn = &btn;
        else if(btn.type == BtnType::JOY) joyBtn = &btn;
    }
    move_finger = look_finger = -1;
    moveAxisX = moveAxisY = 0;
    lookAxisX = lookAxisY = 0;
    pinchZooming = false;
    pinchDistance = 0.0f;
}

void CTouch::Draw()
{
    if(touchButtons.empty() || layoutW != (int)SCREEN_WIDTH || layoutH != (int)SCREEN_HEIGHT)
        Init();

    EnsureTouchUiSpritesLoaded();
    ImGuiIntegration_TouchReset();
    const bool driving = IsDrivingTouchMode();
    CVehicle *enterTarget = driving ? nil : FindNearestEnterableVehicle();
    CVehicle *iconVehicle = driving ? FindPlayerVehicle() : enterTarget;
#ifdef ANDROID
    if (enterTarget != nil)
        CStreaming::RequestModel(enterTarget->GetModelIndex(), STREAMFLAGS_DONT_REMOVE);
#endif
    if(!touchButtons.empty())
    {
        SyncPassengerButton(touchButtons);
        for(Btn& btn: touchButtons)
        {
            btn.wasTouchedLastFrame = btn.touched;
            checkFinger(btn);
            btn.updateRect();
            if(!IsButtonVisible(btn.type, enterTarget))
                continue;
            if(btn.type != BtnType::STICK)
            {
                if(btn.touched)
                    btn.color = btn.type == BtnType::JOY ? CRGBA(92, 187, 255, 210) : CRGBA(66, 180, 88, 95);
                else
                    btn.color = CRGBA(255, 255, 255, 255);
            }
            if(btn.type == BtnType::WIDGET_POSITION_LOOK || btn.type == BtnType::WIDGET_POSITION_RADAR)
                continue;

            float cx = (btn.rect.left + btn.rect.right) * 0.5f;
            float cy = (btn.rect.top + btn.rect.bottom) * 0.5f;
            float radius = Min(btn.rect.right - btn.rect.left, btn.rect.bottom - btn.rect.top) * 0.5f;

            if (btn.type == BtnType::JOY) {
                if (move_finger == -1)
                    continue;
                if (HasTouchSprite(gTouchJoyBaseSprite))
                    DrawTouchSprite(gTouchJoyBaseSprite, btn.rect, CRGBA(255, 255, 255, btn.touched ? 210 : 170));
                else
                    DrawTouchCircle(cx, cy, radius * 1.05f, CRGBA(18, 22, 30, 90), CRGBA(255, 255, 255, 105));
            } else if (btn.type == BtnType::STICK) {
                if (move_finger == -1)
                    continue;
                if (HasTouchSprite(gTouchJoyKnobSprite)) {
                    float knobInsetX = (btn.rect.right - btn.rect.left) * 0.18f;
                    float knobInsetY = (btn.rect.bottom - btn.rect.top) * 0.18f;
                    CRect knobRect(
                            btn.rect.left + knobInsetX,
                            btn.rect.top + knobInsetY,
                            btn.rect.right - knobInsetX,
                            btn.rect.bottom - knobInsetY
                    );
                    DrawTouchSprite(gTouchJoyKnobSprite, knobRect, CRGBA(255, 255, 255, btn.touched ? 235 : 195));
                } else
                    DrawTouchCircle(cx, cy, radius, CRGBA(92, 187, 255, btn.touched ? 220 : 170), CRGBA(255, 255, 255, 140));
            } else {
                CSprite2d *sprite = nil;
                switch (btn.type) {
                    case BtnType::WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM: sprite = &gTouchSprintSprite; break;
                    case BtnType::WIDGET_POSITION_TARGETING_AND_ATTACK: sprite = &gTouchFightSprite; break;
                    case BtnType::WIDGET_POSITION_ENTER_CAR:
                        sprite = iconVehicle != nil && iconVehicle->IsBike() ? &gTouchBikeSprite :
                                 iconVehicle != nil && iconVehicle->IsBoat() ? &gTouchBoatSprite :
                                 iconVehicle != nil && iconVehicle->IsHeli() ? &gTouchChopperSprite :
                                 iconVehicle != nil && iconVehicle->IsPlane() ? &gTouchPlaneSprite :
                                 iconVehicle != nil && iconVehicle->IsTrain() ? &gTouchTrainSprite :
                                 &gTouchExitSprite;
                        break;
                    case BtnType::WIDGET_POSITION_BRAKE: sprite = &gTouchBrakeSprite; break;
                    case BtnType::WIDGET_POSITION_ACCELERATE: sprite = &gTouchAccelSprite; break;
                    case BtnType::WIDGET_POSITION_HORN: sprite = &gTouchHornSprite; break;
                    case BtnType::WIDGET_POSITION_CAM_TOGGLE: sprite = &gTouchCameraSprite; break;
                    case BtnType::WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT: sprite = &gTouchHandbrakeSprite; break;
                    case BtnType::WIDGET_POSITION_VEHICLE_STEER_LEFT: sprite = &gTouchLeftSprite; break;
                    case BtnType::WIDGET_POSITION_VEHICLE_STEER_RIGHT: sprite = &gTouchRightSprite; break;
                    case BtnType::WIDGET_POSITION_ENTER_PASSENGER: sprite = &gTouchPassengerSprite; break;
                    default: break;
                }

                if (sprite != nil && HasTouchSprite(*sprite)) {
                    CRect drawRect = btn.rect;
                    float insetX = (btn.rect.right - btn.rect.left) * 0.06f;
                    float insetY = (btn.rect.bottom - btn.rect.top) * 0.06f;
                    drawRect.left += insetX;
                    drawRect.right -= insetX;
                    drawRect.top += insetY;
                    drawRect.bottom -= insetY;

                    if (btn.type == BtnType::WIDGET_POSITION_ENTER_PASSENGER) {
                        float growX = (drawRect.right - drawRect.left) * (PASSENGER_ICON_SCALE - 1.0f) * 0.5f;
                        float growY = (drawRect.bottom - drawRect.top) * (PASSENGER_ICON_SCALE - 1.0f) * 0.5f;
                        drawRect.left -= growX;
                        drawRect.right += growX;
                        drawRect.top -= growY;
                        drawRect.bottom += growY;
                    }

                    if ((btn.type == BtnType::WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM) && HasTouchSprite(gTouchJoyBaseSprite)) {
                        DrawTouchSprite(gTouchJoyBaseSprite, drawRect, CRGBA(255, 255, 255, 255));
                        if(btn.touched)
                            DrawTouchSprite(gTouchJoyBaseSprite, drawRect, CRGBA(66, 180, 88, 95));
                        float fgInsetX = (drawRect.right - drawRect.left) * 0.08f;
                        float fgInsetY = (drawRect.bottom - drawRect.top) * 0.08f;
                        drawRect.left += fgInsetX;
                        drawRect.right -= fgInsetX;
                        drawRect.top += fgInsetY;
                        drawRect.bottom -= fgInsetY;
                    }
                    DrawTouchSprite(*sprite, drawRect, CRGBA(255, 255, 255, 255));
                    if(btn.touched)
                        DrawTouchSprite(*sprite, drawRect, CRGBA(66, 180, 88, 95));
                    if (btn.type == BtnType::WIDGET_POSITION_ENTER_CAR &&
                        enterTarget != nil && HasTouchSprite(gTouchArrowSprite)) {
                        CPlayerPed *player = FindPlayerPed();
                        if (player != nil) {
                            const CVector relativePos = player->GetPosition() - enterTarget->GetPosition();
                            const CMatrix &cameraMatrix = TheCamera.GetCameraMatrix();
                            const CVector &cameraForward = cameraMatrix.GetForward();
                            const CVector &cameraRight = cameraMatrix.GetRight();
                            const float forwardDistance = DotProduct(relativePos, cameraForward);
                            const float rightDistance = DotProduct(relativePos, cameraRight);
                            const float angle = std::atan2(forwardDistance, rightDistance);
                            const float buttonWidth = btn.rect.right - btn.rect.left;
                            const float buttonHeight = btn.rect.bottom - btn.rect.top;
                            const float arrowCenterX = cx + buttonWidth * 0.51f * std::cos(angle);
                            const float arrowCenterY = cy + buttonHeight * 0.51f * std::sin(angle);
                            const float arrowSize = buttonWidth * 0.22f;

                            DrawTouchSpriteRotated(gTouchArrowSprite, arrowCenterX, arrowCenterY,
                                                   arrowSize, arrowSize, angle + 1.5707963f,
                                                   CRGBA(255, 255, 255, 255));
                        }
                    }
                } else {
                    DrawTouchCircle(cx, cy, radius, CRGBA(255, 255, 255, 255), CRGBA(255, 255, 255, 255));
                    if(btn.touched)
                        DrawTouchCircle(cx, cy, radius, CRGBA(66, 180, 88, 95), CRGBA(66, 180, 88, 95));
                    if (btn.type == BtnType::WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM)
                        DrawTouchLabel(cx, cy, "SPRINT", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.45f));
                    else if (btn.type == BtnType::WIDGET_POSITION_TARGETING_AND_ATTACK)
                        DrawTouchLabel(cx, cy, "PUNCH", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.45f));
                    else if (btn.type == BtnType::WIDGET_POSITION_ENTER_CAR)
                        DrawTouchLabel(cx, cy, "CAR", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.55f));
                    else if (btn.type == BtnType::WIDGET_POSITION_BRAKE)
                        DrawTouchLabel(cx, cy, "-", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.55f));
                    else if (btn.type == BtnType::WIDGET_POSITION_ACCELERATE)
                        DrawTouchLabel(cx, cy, "+", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.55f));
                    else if (btn.type == BtnType::WIDGET_POSITION_HORN)
                        DrawTouchLabel(cx, cy, "HORN", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.45f));
                    else if (btn.type == BtnType::WIDGET_POSITION_CAM_TOGGLE)
                        DrawTouchLabel(cx, cy, "C", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.55f));
                    else if (btn.type == BtnType::WIDGET_POSITION_ENTER_PASSENGER)
                        DrawTouchLabel(cx, cy, "PASS", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.45f));
                    else if (btn.type == BtnType::WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT)
                        DrawTouchLabel(cx, cy, "HANDBRAKE", CRGBA(255, 255, 255, 230), SCREEN_SCALE_X(0.35f));
                }
            }
        }
        UpdateStick();
        UpdatePinchZoom();
        UpdateLook();
    }
}

static bool
IsPointInRect(float x, float y, const CRect &rect)
{
    return x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom;
}

void CTouch::UpdatePinchZoom()
{
    const Btn *look = nullptr;
    for(const Btn &btn : touchButtons) {
        if(btn.type == BtnType::WIDGET_POSITION_LOOK && IsButtonVisible(btn.type)) {
            look = &btn;
            break;
        }
    }

    int fingers[2] = { -1, -1 };
    int count = 0;
    if(look) {
        for(int i = 0; i < 10 && count < 2; ++i) {
            const TouchInfo &touch = touchInfo[i];
            if(!touch.pressed || i == move_finger || !IsPointInRect(touch.x, touch.y, look->rect))
                continue;

            bool overlapsActionButton = false;
            for(const Btn &btn : touchButtons) {
                if(btn.type == BtnType::WIDGET_POSITION_LOOK ||
                   btn.type == BtnType::JOY || btn.type == BtnType::STICK ||
                   !IsButtonVisible(btn.type))
                    continue;
                if(IsPointInRect(touch.x, touch.y, btn.rect)) {
                    overlapsActionButton = true;
                    break;
                }
            }
            if(!overlapsActionButton)
                fingers[count++] = i;
        }
    }

    if(count < 2) {
        pinchZooming = false;
        pinchDistance = 0.0f;
        return;
    }

    const float dx = touchInfo[fingers[0]].x - touchInfo[fingers[1]].x;
    const float dy = touchInfo[fingers[0]].y - touchInfo[fingers[1]].y;
    pinchDistance = std::sqrt(dx * dx + dy * dy);
    pinchZooming = true;
    lookAxisX = lookAxisY = 0;
    smoothedLookX = smoothedLookY = 0.0f;
    for(const int finger : fingers) {
        touchInfo[finger].dx = 0.0f;
        touchInfo[finger].dy = 0.0f;
    }
}

void CTouch::UpdateLook()
{
    if(pinchZooming) {
        look_finger = -1;
        lookAxisX = lookAxisY = 0;
        smoothedLookX = smoothedLookY = 0.0f;
        return;
    }

    int firstLookTouch = -1;
    const Btn *lookButton = nil;
    for (const Btn &btn : touchButtons) {
        if (btn.type == BtnType::WIDGET_POSITION_LOOK) {
            lookButton = &btn;
            break;
        }
    }

    if (lookButton != nil) {
        for (int i = 0; i < 10; i++) {
            const TouchInfo &touch = touchInfo[i];
            if (!touch.pressed || i == move_finger ||
                touch.startX < lookButton->rect.left || touch.startX > lookButton->rect.right ||
                touch.startY < lookButton->rect.top || touch.startY > lookButton->rect.bottom)
                continue;

            bool overlapsActionButton = false;
            for (const Btn &other : touchButtons) {
                if (other.type == BtnType::WIDGET_POSITION_LOOK || !IsButtonVisible(other.type))
                    continue;
                if (touch.startX >= other.rect.left && touch.startX <= other.rect.right &&
                    touch.startY >= other.rect.top && touch.startY <= other.rect.bottom) {
                    overlapsActionButton = true;
                    break;
                }
            }
            if (overlapsActionButton)
                continue;

            firstLookTouch = i;
            break;
        }
    }

    look_finger = firstLookTouch;

    bool driving = IsDrivingTouchMode();
    float activeSmoothing = driving ? 0.42f : 0.36f;
    float releaseSmoothing = driving ? 0.46f : 0.28f;
    if(look_finger != -1 && touchInfo[look_finger].pressed)
    {
        float normX = touchInfo[look_finger].dx / Max(1.0f, float(SCREEN_WIDTH));
        float normY = touchInfo[look_finger].dy / Max(1.0f, float(SCREEN_HEIGHT));
        float lookX = normX * (driving ? 260000.0f : 210000.0f);
        float lookY = normY * (driving ? 110000.0f : 125000.0f);
        float deadzone = driving ? 0.18f : 0.10f;

        if(Abs(lookX) < deadzone)
            lookX = 0.0f;
        if(Abs(lookY) < deadzone)
            lookY = 0.0f;

        if(lookX != 0.0f){
            float xdir = lookX < 0.0f ? -1.0f : 1.0f;
            float absX = Abs(lookX);
            if (driving)
                lookX = xdir * Min(127.0f, absX * 2.10f + Pow(absX, 1.03f) * 0.24f);
            else
                lookX = xdir * Min(127.0f, absX * 1.55f + Pow(absX, 1.16f) * 0.11f);
        }
        if(lookY != 0.0f){
            float ydir = lookY < 0.0f ? -1.0f : 1.0f;
            float absY = Abs(lookY);
            if (driving)
                lookY = ydir * Min(92.0f, absY * 1.05f + Pow(absY, 1.02f) * 0.08f);
            else
                lookY = ydir * Min(108.0f, absY * 1.05f + Pow(absY, 1.14f) * 0.08f);
        }

        smoothedLookX = smoothedLookX * (1.0f - activeSmoothing) + lookX * activeSmoothing;
        smoothedLookY = smoothedLookY * (1.0f - activeSmoothing) + lookY * activeSmoothing;

        touchInfo[look_finger].dx = 0.0f;
        touchInfo[look_finger].dy = 0.0f;
    }
    else
    {
        look_finger = -1;
        lookAxisX = lookAxisY = 0;
        smoothedLookX += (0.0f - smoothedLookX) * releaseSmoothing;
        smoothedLookY += (0.0f - smoothedLookY) * releaseSmoothing;
    }

    lookAxisX = Clamp((int32)smoothedLookX, -127, 127);
    lookAxisY = Clamp((int32)smoothedLookY, -127, 127);
}

void CTouch::UpdateStick()
{
    if (!stickBtn || !joyBtn)
        return;

    if (IsDrivingTouchMode() && !IsFlyingTouchMode()) {
        move_finger = -1;
        moveAxisX = moveAxisY = 0;
        stickBtn->setCenter(joyBtn->getCenter());
        return;
    }

    float stickX;
    float stickY;

    float joyCenterX = (joyBtn->rect.left + joyBtn->rect.right) / 2.0f;
    float joyCenterY = (joyBtn->rect.top + joyBtn->rect.bottom) / 2.0f;

    if(move_finger == -1)
    {
        stickBtn->setCenter(joyBtn->getCenter());
        moveAxisX = moveAxisY = 0;
        return;
    }
    if (!touchInfo[move_finger].pressed)
    {
        move_finger = -1;
        return;
    }
    else
    {
        float dx = touchInfo[move_finger].x - joyCenterX;
        float dy = touchInfo[move_finger].y - joyCenterY;
        float distance = std::sqrt(dx * dx + dy * dy);

        const float STICK_RADIUS = Max(1.0f, (joyBtn->rect.right - joyBtn->rect.left) * 0.5f);

        if (distance > STICK_RADIUS) {
            float scale = STICK_RADIUS / distance;
            dx *= scale;
            dy *= scale;
        }

        float newStickX = joyCenterX + dx;
        float newStickY = joyCenterY + dy;

        float aspect   = SCREEN_WIDTH / SCREEN_HEIGHT;
        float virtualW = SCREEN_HEIGHT * aspect;
        float offsetX  = (SCREEN_WIDTH - virtualW) * 0.5f;

        float normX = (newStickX - offsetX) / virtualW;

        stickBtn->setCenter((newStickX - offsetX) / virtualW,  newStickY / SCREEN_HEIGHT);

        auto stickCenter = stickBtn->getCenter();
        float stickCenterX = stickCenter.first * SCREEN_WIDTH;
        float stickCenterY = stickCenter.second * SCREEN_HEIGHT;

        float moveX = (joyCenterX - stickCenterX) / STICK_RADIUS;
        float moveY = (joyCenterY - stickCenterY) / STICK_RADIUS;

        moveAxisX = Clamp((int32)(-moveX * 128.0f), -127, 127);
        moveAxisY = Clamp((int32)(-moveY * 128.0f), -127, 127);
    }
}

static const float JOY_ZONE_X1 = 0.0f;
static const float JOY_ZONE_Y1 = 0.28f;
static const float JOY_ZONE_X2 = 0.46f;
static const float JOY_ZONE_Y2 = 1.0f;

static CRect
ComputeJoyZoneRect(void)
{
    float aspect = SCREEN_WIDTH / SCREEN_HEIGHT;
    float virtualW = SCREEN_HEIGHT * aspect;
    float offsetX = (SCREEN_WIDTH - virtualW) * 0.5f;
    return CRect(offsetX + JOY_ZONE_X1 * virtualW, JOY_ZONE_Y1 * SCREEN_HEIGHT,
                 offsetX + JOY_ZONE_X2 * virtualW, JOY_ZONE_Y2 * SCREEN_HEIGHT);
}

static bool
IsPointOverOtherButton(const std::vector<Btn> &buttons, float x, float y)
{
    for(const Btn &other : buttons){
        if(other.type == BtnType::WIDGET_POSITION_LOOK || !IsButtonVisible(other.type))
            continue;
        if(IsPointInRect(x, y, other.rect))
            return true;
    }
    return false;
}

void CTouch::checkFinger(Btn& btn)
{
    btn.touched = false;
    if(!IsButtonVisible(btn.type))
        return;

    if((btn.type == BtnType::JOY || btn.type == BtnType::STICK) && move_finger != -1)
    {
        if(touchInfo[move_finger].pressed)
        {
            btn.touched = true;
            btn.fingerID = move_finger;
        }
        return;
    }

    for(int i = 0; i < 10; i++)
    {
        const TouchInfo &touch = touchInfo[i];
        if(!touch.pressed)
            continue;

        if(btn.type == BtnType::JOY)
        {
            CRect zone = ComputeJoyZoneRect();
            if(i == look_finger ||
               !IsPointInRect(touch.startX, touch.startY, zone) ||
               !IsPointInRect(touch.x, touch.y, zone))
                continue;

            float normX = touch.x / Max(SCREEN_WIDTH, 1.0f);
            float normY = touch.y / Max(SCREEN_HEIGHT, 1.0f);
            btn.setCenter(normX, normY);
            btn.updateRect();
            if(stickBtn)
            {
                stickBtn->setCenter(btn.getCenter());
                stickBtn->updateRect();
            }
            btn.touched = true;
            btn.fingerID = i;
            move_finger = i;
            return;
        }
        if(btn.type == BtnType::STICK)
            continue;

        if(btn.type == BtnType::WIDGET_POSITION_LOOK)
        {
            if(!IsPointInRect(touch.x, touch.y, btn.rect) ||
               IsPointOverOtherButton(touchButtons, touch.x, touch.y))
                continue;
            btn.touched = true;
            btn.fingerID = i;
            look_finger = i;
            return;
        }

        if(i == move_finger || i == look_finger)
            continue;
        if(IsPointInRect(touch.startX, touch.startY, btn.rect) &&
           IsPointInRect(touch.x, touch.y, btn.rect))
        {
            btn.touched = true;
            btn.fingerID = i;
            return;
        }
    }
}
