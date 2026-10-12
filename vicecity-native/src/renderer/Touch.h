#pragma once
#include "common.h"
#include <vector>

enum BtnType{
    DEFAULT,
    STICK,
    JOY,
    WIDGET_POSITION_ENTER_CAR,
    WIDGET_POSITION_VEHICLE_STEER_LEFT,
    WIDGET_POSITION_VEHICLE_STEER_RIGHT,
    WIDGET_POSITION_BRAKE,
    WIDGET_POSITION_ACCELERATE,
    WIDGET_POSITION_BUTTON_SPRINT_AND_SWIM,
    WIDGET_POSITION_TARGETING_AND_ATTACK,
    WIDGET_POSITION_LOOK,
    WIDGET_POSITION_RADAR,
    WIDGET_POSITION_HORN,
    WIDGET_POSITION_CAM_TOGGLE,
    WIDGET_POSITION_HANDBRAKE_AND_AIR_SHOOT,
    WIDGET_POSITION_ENTER_PASSENGER
};

class Btn
{
public:
    Btn(float x1, float y1, float x2, float y2, BtnType type, CRGBA color, bool preserveAspect);
    float x1, y1, x2, y2;
    CRect rect;
    CRGBA color;
    BtnType type;
    bool preserveAspect;
    bool touched = false;
    int fingerID = -1;
    bool wasTouchedLastFrame = false;

    // x1..y2 are normalized to the screen (0..1 of width / height).
    // For preserveAspect buttons the height is derived from the width so that the button is a
    // square in pixels, but the vertical CENTER from the layout is kept (previously the top edge
    // was kept, which shifted every button down by an aspect-dependent amount).
    CRect makeBtnRect(float normX1, float normY1, float normX2, float normY2) {
        const float W = SCREEN_WIDTH;
        const float H = Max(SCREEN_HEIGHT, 1.0f);

        if(preserveAspect){
            float cy = (y1 + y2) * 0.5f;
            float h = (x2 - x1) * (W / H);
            y1 = cy - h * 0.5f;
            y2 = cy + h * 0.5f;
            normY1 = y1;
            normY2 = y2;
        }

        return CRect(normX1 * W, normY1 * H, normX2 * W, normY2 * H);
    }

    std::pair<float,float>getCenter(){
        float x = x1 + (x2 - x1) / 2;
        float y = y1 + (y2 - y1) / 2;
        return std::make_pair(x, y);
    }

    void setCenter(float x, float y){
        float halfX = (x2 - x1) / 2;
        float halfY = (y2 - y1) / 2;

        x1 = x - halfX;
        x2 = x + halfX;
        y1 = y - halfY;
        y2 = y + halfY;
    }
    void setCenter(const std::pair<float, float> &center)
    {
        setCenter(center.first, center.second);
    }

    void updateRect(){rect = makeBtnRect(x1, y1, x2, y2);}
};

class CTouch
{
public:
    void Init();
    void Draw();
    void UpdateStick();
    void UpdateLook();
    void UpdatePinchZoom();
    void checkFinger(Btn& btn);
    void updateButton(Btn& btn);

    bool getButtonJustDown(BtnType type){
        for(const Btn& btn : touchButtons)
        {
            if(btn.type == type && btn.touched && !btn.wasTouchedLastFrame)
            {
#ifdef ANDROID
                if (type == BtnType::WIDGET_POSITION_RADAR) {
                    // AndroidShowSettingsMenu();
                    return false;
                }
#endif
                return true;
            }
        }
        return false;
    }

    bool getButtonJustUp(BtnType type){
        for(const Btn& btn : touchButtons)
            if(btn.type == type && !btn.touched && btn.wasTouchedLastFrame)
                return true;
        return false;
    }

    bool getButton(BtnType type){
        for(const Btn& btn : touchButtons)
        {
            if(btn.type == type && btn.touched)
                return true;
        }
        return false;
    }

    int16 moveAxisX, moveAxisY;
    int16 lookAxisX, lookAxisY; //Oh god..
    float smoothedLookX = 0.0f;
    float smoothedLookY = 0.0f;
    int move_finger = -1;
    int look_finger = -1;
    // Screen size the buttons were laid out for; Draw() re-initialises when it changes.
    int layoutW = 0, layoutH = 0;
    bool IsPinchZooming() const { return pinchZooming; }
    float GetPinchDistance() const { return pinchDistance; }

private:
    std::vector<Btn> touchButtons;
    Btn* stickBtn = nullptr;
    Btn* joyBtn = nullptr;
    bool pinchZooming = false;
    float pinchDistance = 0.0f;
};

class CVehicle;
CVehicle *FindNearestEnterableVehicle(void);
