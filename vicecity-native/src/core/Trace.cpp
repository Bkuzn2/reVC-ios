#include "Trace.h"

#include "Timer.h"

#include <cstdarg>
#include <cmath>
#include <cstring>

#ifdef ANDROID
#include <android/log.h>
#include "AnimBlendAssociation.h"
#include "AnimBlendHierarchy.h"
#include "AnimManager.h"
#include "Bones.h"
#include "Camera.h"
#include "Draw.h"
#include "Ped.h"
#include "PedModelInfo.h"
#include "PlayerInfo.h"
#include "PlayerPed.h"
#include "RpAnimBlend.h"
#include "RwHelper.h"
#endif

namespace RevcTrace
{
#ifdef ANDROID
struct TraceState
{
	uint32 frame = 0xFFFFFFFFu;
	bool markerLogged = false;
	bool firstLookLogged = false;
	bool firstBadLogged = false;
	bool firstPedBadLogged = false;
	bool lookActive = false;
	bool prevLookInputActive = false;
	bool playerAdded = false;
	bool playerPreRendered = false;
	bool playerRendered = false;
	bool touchLayoutLogged = false;
	bool touchGuardCorrupted = false;
	uint32 lastRenderSummaryFrame = 0xFFFFFFFFu;
	uint32 lastPedTransformFrame = 0xFFFFFFFFu;
	uint32 lastPedStateFrame = 0xFFFFFFFFu;
	uint32 lastAnimDumpFrame = 0xFFFFFFFFu;
	uint32 lastFollowPedCameraFrame = 0xFFFFFFFFu;
	uint32 lastPostCameraFrame = 0xFFFFFFFFu;
	uint32 pedSnapshotBudget = 0;
	int16 moveX = 0;
	int16 moveY = 0;
	int16 lookX = 0;
	int16 lookY = 0;
	int16 walkX = 0;
	int16 walkY = 0;
	int moveFinger = -1;
	int lookFinger = -1;
	int prevMoveFinger = -1;
	bool prevTouchMoveNonZero = false;
	bool prevPadMoveNonZero = false;
	bool prevRendered = true;
	int prevDisableFlags = 0;
	int prevPedVisible = -1;
	int prevPedState = -1;
	int prevDetailedPedState = -1;
	int prevLastPedState = -1;
	int prevMoveState = -1;
	int prevStoredMoveState = -1;
	int prevWaitState = -1;
	int prevWaitTimer = -1;
	int prevPedType = -1;
	int prevHealth = -1;
	int prevArmour = -1;
	int prevPedFlags = -1;
	int prevCamMode = -9999;
	int prevReqMode = -9999;
	int prevActiveCam = -1;
	const void *prevTarget = nil;
};

static TraceState gTrace;
static const bool TRACE_ENABLED = false;

static void
Raw(const char *fmt, ...)
{
	if(!TRACE_ENABLED)
		return;
	va_list args;
	va_start(args, fmt);
	__android_log_vprint(ANDROID_LOG_ERROR, "REVC_TRACE", fmt, args);
	va_end(args);
}

static void
BeginFrame(uint32 frame)
{
	if(gTrace.frame == frame)
		return;

	if(gTrace.frame != 0xFFFFFFFFu && gTrace.lookActive && !gTrace.playerRendered){
		Raw("LOOK_RENDER_SUMMARY frame=%u function=frame_rollover addedToRenderList=%d "
		    "preRenderCalled=%d renderCalled=%d visibility=%d bIsVisible=%d "
		    "rwObject=%p alpha=%d cameraMode=%d",
		    gTrace.frame, gTrace.playerAdded, gTrace.playerPreRendered,
		    gTrace.playerRendered, -1, -1, nil, -1, gTrace.prevCamMode);
	}

	gTrace.frame = frame;
	gTrace.lookActive = false;
	gTrace.playerAdded = false;
	gTrace.playerPreRendered = false;
	gTrace.playerRendered = false;
}

static void
FirstBad(const char *reason)
{
	if(gTrace.firstBadLogged || !gTrace.lookActive)
		return;
	gTrace.firstBadLogged = true;
	Raw("FIRST_BAD_EVENT frame=%u reason=%s look=(%d,%d) moveTouch=(%d,%d) movePad=(%d,%d) "
	    "cameraMode=%d ReqMode=%d disableFlags=%d pedVisible=%d pedRendered=%d",
	    CTimer::GetFrameCounter(), reason, gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY,
	    gTrace.walkX, gTrace.walkY, gTrace.prevCamMode, gTrace.prevReqMode,
	    gTrace.prevDisableFlags, gTrace.prevPedVisible, gTrace.playerRendered);
}

void
LogNativeBuildMarker(void)
{
	if(gTrace.markerLogged)
		return;
	gTrace.markerLogged = true;
	Raw("NATIVE_BUILD_MARKER commit=a01bc89 build=ped_anim_trace_v1 cache=C:/Users/Anton/Desktop/revc");
}

void
Heartbeat(const char *function)
{
	static uint32 counter = 0;
	if((counter++ % 120) == 0)
		Raw("HEARTBEAT frame=%u function=%s", CTimer::GetFrameCounter(), function);
}

void
LogCameraReqSource(const char *function, int16 oldReqMode, int16 newReqMode,
                  int16 currentMode, int activeCam, int16 lookX, int16 lookY,
                  int16 moveX, int16 moveY, int cameraButton, int targetButton,
                  int aimButton, int weapon, const char *targetType)
{
	Raw("CAM_REQ_SOURCE frame=%u function=%s oldReqMode=%d newReqMode=%d currentMode=%d "
	    "activeCam=%d lookAxis=(%d,%d) moveAxis=(%d,%d) cameraButton=%d targetButton=%d "
	    "aimButton=%d weapon=%d pedOrVehicle=%s",
	    CTimer::GetFrameCounter(), function, oldReqMode, newReqMode, currentMode, activeCam,
	    lookX, lookY, moveX, moveY, cameraButton, targetButton, aimButton, weapon, targetType);
}

void
LogCameraState(const char *function, int16 reqMode, int16 mode, int activeCam,
               const void *target, bool firstPerson, int disableFlags,
               int pedVisible, int pedState)
{
	BeginFrame(CTimer::GetFrameCounter());
	if(gTrace.prevReqMode != reqMode)
		Raw("REQ_MODE_CHANGE frame=%u function=%s old=%d new=%d currentMode=%d",
		    gTrace.frame, function, gTrace.prevReqMode, reqMode, mode);
	if(gTrace.prevCamMode != mode){
		Raw("CAM_MODE_CHANGE frame=%u function=%s old=%d new=%d req=%d",
		    gTrace.frame, function, gTrace.prevCamMode, mode, reqMode);
		FirstBad("camera_mode_changed");
	}
	if(gTrace.prevActiveCam != activeCam)
		Raw("ACTIVE_CAM_CHANGE frame=%u function=%s old=%d new=%d req=%d mode=%d",
		    gTrace.frame, function, gTrace.prevActiveCam, activeCam, reqMode, mode);
	if(gTrace.prevTarget != target){
		Raw("CAM_TARGET_CHANGE frame=%u function=%s old=%p new=%p req=%d mode=%d",
		    gTrace.frame, function, gTrace.prevTarget, target, reqMode, mode);
		FirstBad("camera_target_changed");
	}
	if(gTrace.prevDisableFlags != disableFlags){
		Raw("PLAYER_DISABLE_FLAGS_CHANGE frame=%u function=%s old=%d new=%d req=%d mode=%d",
		    gTrace.frame, function, gTrace.prevDisableFlags, disableFlags, reqMode, mode);
		if(disableFlags != 0)
			FirstBad("player_controls_disabled");
	}
	if(gTrace.prevPedVisible == 1 && pedVisible == 0)
		FirstBad("ped_visibility_false");
	if(gTrace.prevPedVisible != pedVisible)
		Raw("PED_VISIBILITY_CHANGE frame=%u function=%s old=%d new=%d req=%d mode=%d",
		    gTrace.frame, function, gTrace.prevPedVisible, pedVisible, reqMode, mode);
	if(gTrace.prevPedState != -1 && gTrace.prevPedState != pedState)
		FirstBad("ped_state_changed");
	if(gTrace.prevPedState != pedState)
		Raw("PED_STATE_CHANGE frame=%u function=%s old=%d new=%d req=%d mode=%d",
		    gTrace.frame, function, gTrace.prevPedState, pedState, reqMode, mode);

	gTrace.prevReqMode = reqMode;
	gTrace.prevCamMode = mode;
	gTrace.prevActiveCam = activeCam;
	gTrace.prevTarget = target;
	gTrace.prevDisableFlags = disableFlags;
	gTrace.prevPedVisible = pedVisible;
	gTrace.prevPedState = pedState;
	(void)firstPerson;
}

void
LogTouchState(int16 moveX, int16 moveY, int16 lookX, int16 lookY,
              int moveFinger, int lookFinger, bool moveFingerPressed)
{
	BeginFrame(CTimer::GetFrameCounter());
	const bool touchMoveNonZero = moveX != 0 || moveY != 0;
	const bool nowLookActive = lookX != 0 || lookY != 0;
	gTrace.lookActive = gTrace.lookActive || nowLookActive;
	gTrace.moveX = moveX;
	gTrace.moveY = moveY;
	gTrace.lookX = lookX;
	gTrace.lookY = lookY;
	gTrace.moveFinger = moveFinger;
	gTrace.lookFinger = lookFinger;

	if(nowLookActive || touchMoveNonZero || moveFinger != gTrace.prevMoveFinger)
		Raw("TOUCH_STATE frame=%u moveAxis=(%d,%d) lookAxis=(%d,%d) moveFinger=%d "
		    "lookFinger=%d moveFingerPressed=%d",
		    gTrace.frame, moveX, moveY, lookX, lookY, moveFinger, lookFinger, moveFingerPressed);
	if(nowLookActive && !gTrace.prevLookInputActive){
		gTrace.pedSnapshotBudget = 12;
		Raw("PED_TRACE_TRIGGER frame=%u reason=first_nonzero_look look=(%d,%d) move=(%d,%d)",
		    gTrace.frame, lookX, lookY, moveX, moveY);
	}
	if(!nowLookActive && gTrace.prevLookInputActive){
		gTrace.pedSnapshotBudget = Max(gTrace.pedSnapshotBudget, 5u);
		Raw("PED_TRACE_TRIGGER frame=%u reason=look_release look=(%d,%d) move=(%d,%d)",
		    gTrace.frame, lookX, lookY, moveX, moveY);
	}
	if(nowLookActive && gTrace.prevMoveFinger >= 0 && moveFinger < 0)
		FirstBad("move_finger_lost");
	if(nowLookActive && gTrace.prevTouchMoveNonZero && !touchMoveNonZero)
		FirstBad("touch_move_axis_zero");

	gTrace.prevMoveFinger = moveFinger;
	gTrace.prevTouchMoveNonZero = touchMoveNonZero;
	gTrace.prevLookInputActive = nowLookActive;
}

void
LogLookFirstNonZero(int16 lookX, int16 lookY, int16 moveX, int16 moveY,
                    int moveFinger, int lookFinger,
                    bool touch0Pressed, float touch0X, float touch0Y, float touch0Dx, float touch0Dy,
                    bool touch1Pressed, float touch1X, float touch1Y, float touch1Dx, float touch1Dy,
                    int16 leftStickX, int16 leftStickY, int16 cameraMode, int activeCam,
                    bool firstPerson, const void *cameraTarget, const void *ped,
                    int pedVisible, int pedState, int disableFlags)
{
	if(gTrace.firstLookLogged || (lookX == 0 && lookY == 0))
		return;
	gTrace.firstLookLogged = true;
	Raw("LOOK_FIRST_NONZERO frame=%u look=(%d,%d) move=(%d,%d) moveFinger=%d lookFinger=%d "
	    "touch0 pressed/x/y/dx/dy=%d/%.1f/%.1f/%.1f/%.1f "
	    "touch1 pressed/x/y/dx/dy=%d/%.1f/%.1f/%.1f/%.1f "
	    "padLeftStick=(%d,%d) cameraMode=%d activeCam=%d firstPerson=%d cameraTarget=%p "
	    "ped=%p pedVisible=%d pedState=%d disableFlags=%d",
	    CTimer::GetFrameCounter(), lookX, lookY, moveX, moveY, moveFinger, lookFinger,
	    touch0Pressed, touch0X, touch0Y, touch0Dx, touch0Dy,
	    touch1Pressed, touch1X, touch1Y, touch1Dx, touch1Dy,
	    leftStickX, leftStickY, cameraMode, activeCam, firstPerson, cameraTarget,
	    ped, pedVisible, pedState, disableFlags);
}

void
LogLookReturn(const char *function, int16 value, int16 touchAxis, int16 otherTouchAxis,
              int16 moveX, int16 moveY, int moveFinger, int lookFinger,
              int16 leftStickX, int16 leftStickY, int disableFlags)
{
	BeginFrame(CTimer::GetFrameCounter());
	static int16 prevLR = 0;
	static int16 prevUD = 0;
	int16 &prev = strstr(function, "LeftRight") ? prevLR : prevUD;
	if((value != prev) || value != 0)
		Raw("LOOK_RETURN frame=%u function=%s value=%d prev=%d touchAxis=%d otherTouchAxis=%d "
		    "move=(%d,%d) moveFinger=%d lookFinger=%d leftStick=(%d,%d) disableFlags=%d",
		    gTrace.frame, function, value, prev, touchAxis, otherTouchAxis, moveX, moveY,
		    moveFinger, lookFinger, leftStickX, leftStickY, disableFlags);
	gTrace.lookActive = gTrace.lookActive || value != 0 || touchAxis != 0 || otherTouchAxis != 0;
	prev = value;
	Heartbeat(function);
}

void
LogWalkReturn(const char *function, int16 value, int16 touchAxis, int16 otherTouchAxis,
              int16 leftStickX, int16 leftStickY, int disableFlags)
{
	BeginFrame(CTimer::GetFrameCounter());
	static int16 prevLR = 0;
	static int16 prevUD = 0;
	const bool leftRight = strstr(function, "LeftRight") != nil;
	int16 &prev = leftRight ? prevLR : prevUD;
	const bool padMoveNonZero = value != 0 || (leftRight ? gTrace.walkY : gTrace.walkX) != 0;
	if(value != prev || value != 0 || gTrace.lookActive)
		Raw("WALK_RETURN frame=%u function=%s value=%d prev=%d touchAxis=%d otherTouchAxis=%d "
		    "leftStick=(%d,%d) disableFlags=%d",
		    gTrace.frame, function, value, prev, touchAxis, otherTouchAxis,
		    leftStickX, leftStickY, disableFlags);
	if(leftRight)
		gTrace.walkX = value;
	else
		gTrace.walkY = value;
	if(gTrace.lookActive && gTrace.prevPadMoveNonZero && !padMoveNonZero)
		FirstBad("pad_walk_return_zero");
	gTrace.prevPadMoveNonZero = padMoveNonZero;
	prev = value;
	Heartbeat(function);
}

void
LogLookConsumer(const char *function, float inputX, float inputY, int16 modeBefore)
{
	if(inputX == 0.0f && inputY == 0.0f)
		return;
	BeginFrame(CTimer::GetFrameCounter());
	Raw("LOOK_CONSUMER frame=%u function=%s inputX=%.3f inputY=%.3f modeBefore=%d",
	    gTrace.frame, function, inputX, inputY, modeBefore);
}

void
LogPlayerMovement(const char *function, float inputX, float inputY, int disableFlags,
                  int pedState, float moveSpeed, bool applied)
{
	if(!gTrace.lookActive && inputX == 0.0f && inputY == 0.0f)
		return;
	Raw("PLAYER_MOVE_CONSUMER frame=%u function=%s input=(%.3f,%.3f) disableFlags=%d "
	    "pedState=%d moveSpeed=%.4f applied=%d",
	    CTimer::GetFrameCounter(), function, inputX, inputY, disableFlags, pedState, moveSpeed, applied);
	if(gTrace.lookActive && !applied && (inputX != 0.0f || inputY != 0.0f))
		FirstBad("player_movement_not_applied");
}

void MarkPlayerAdded(void) { BeginFrame(CTimer::GetFrameCounter()); gTrace.playerAdded = true; }
void MarkPlayerPreRendered(void) { BeginFrame(CTimer::GetFrameCounter()); gTrace.playerPreRendered = true; }
void MarkPlayerRendered(void) { BeginFrame(CTimer::GetFrameCounter()); gTrace.playerRendered = true; }

void
LogRenderSummary(const char *function, bool addedToRenderList, bool preRenderCalled,
                 bool renderCalled, int visibility, const void *rwObject, int pedVisible,
                 int alpha, int16 cameraMode)
{
	BeginFrame(CTimer::GetFrameCounter());
	if(gTrace.lastRenderSummaryFrame == gTrace.frame)
		return;
	gTrace.lastRenderSummaryFrame = gTrace.frame;
	if(!gTrace.lookActive && renderCalled)
		return;
	Raw("LOOK_RENDER_SUMMARY frame=%u function=%s addedToRenderList=%d preRenderCalled=%d "
	    "renderCalled=%d visibility=%d bIsVisible=%d rwObject=%p alpha=%d cameraMode=%d",
	    gTrace.frame, function, addedToRenderList, preRenderCalled, renderCalled,
	    visibility, pedVisible, rwObject, alpha, cameraMode);
	Raw("PED_RENDER_TRACE frame=%u addedToRenderList=%d preRenderCalled=%d renderCalled=%d "
	    "bIsVisible=%d rwObject=%p alpha=%d cameraMode=%d",
	    gTrace.frame, addedToRenderList, preRenderCalled, renderCalled, pedVisible,
	    rwObject, alpha, cameraMode);
	if(gTrace.lookActive && !renderCalled)
		FirstBad("ped_not_rendered");
	gTrace.prevRendered = renderCalled;
}

bool
IsLookActive(void)
{
	if(!TRACE_ENABLED)
		return false;
	return gTrace.lookActive || gTrace.lookX != 0 || gTrace.lookY != 0;
}

int16 LastLookX(void) { return gTrace.lookX; }
int16 LastLookY(void) { return gTrace.lookY; }
int16 LastMoveX(void) { return gTrace.moveX; }
int16 LastMoveY(void) { return gTrace.moveY; }

static bool
ShouldTracePed(void)
{
	return IsLookActive() || gTrace.pedSnapshotBudget > 0;
}

static float Sq(float v) { return v*v; }

static bool
Finite(float v)
{
	return std::isfinite(v);
}

static bool
Finite(const CVector &v)
{
	return Finite(v.x) && Finite(v.y) && Finite(v.z);
}

static CVector
Vec(const RwV3d *v)
{
	return v ? CVector(v->x, v->y, v->z) : CVector(0.0f, 0.0f, 0.0f);
}

static float
Len(const CVector &v)
{
	return std::sqrt(Sq(v.x) + Sq(v.y) + Sq(v.z));
}

static float
Det(const CVector &r, const CVector &f, const CVector &u)
{
	return r.x*(f.y*u.z - f.z*u.y) - r.y*(f.x*u.z - f.z*u.x) + r.z*(f.x*u.y - f.y*u.x);
}

static bool
MatrixBasisLooksBad(const CVector &r, const CVector &f, const CVector &u, const CVector &p)
{
	if(!Finite(r) || !Finite(f) || !Finite(u) || !Finite(p))
		return true;
	const float lr = Len(r);
	const float lf = Len(f);
	const float lu = Len(u);
	if(lr < 0.25f || lf < 0.25f || lu < 0.25f || lr > 4.0f || lf > 4.0f || lu > 4.0f)
		return true;
	if(Abs(DotProduct(r, f)) > 0.45f || Abs(DotProduct(r, u)) > 0.45f || Abs(DotProduct(f, u)) > 0.45f)
		return true;
	return false;
}

static bool
EntityMatrixLooksBad(const CVector &r, const CVector &f, const CVector &u, const CVector &p)
{
	if(MatrixBasisLooksBad(r, f, u, p))
		return true;
	return u.z < 0.35f;
}

static void
PedFirstBad(const char *reason, const CVector &entityUp, const CVector &rootUp)
{
	if(gTrace.firstPedBadLogged)
		return;
	gTrace.firstPedBadLogged = true;
	Raw("FIRST_PED_BAD_EVENT frame=%u reason=%s lookX=%d lookY=%d moveX=%d moveY=%d "
	    "pedState=%d moveState=%d entityUp=(%.4f,%.4f,%.4f) rootUp=(%.4f,%.4f,%.4f)",
	    CTimer::GetFrameCounter(), reason, gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY,
	    gTrace.prevDetailedPedState, gTrace.prevMoveState,
	    entityUp.x, entityUp.y, entityUp.z, rootUp.x, rootUp.y, rootUp.z);
	gTrace.pedSnapshotBudget = Max(gTrace.pedSnapshotBudget, 8u);
}

static void
LogMatrix(const char *tag, const char *function, const char *matrixType,
          const CVector &right, const CVector &forward, const CVector &up, const CVector &pos)
{
	const float rr = Len(right);
	const float fl = Len(forward);
	const float ul = Len(up);
	const float rf = DotProduct(right, forward);
	const float ru = DotProduct(right, up);
	const float fu = DotProduct(forward, up);
	const float det = Det(right, forward, up);
	Raw("%s frame=%u function=%s matrixType=%s pos=(%.4f,%.4f,%.4f) "
	    "right=(%.4f,%.4f,%.4f) forward=(%.4f,%.4f,%.4f) up=(%.4f,%.4f,%.4f) "
	    "lens=(%.4f,%.4f,%.4f) dots=(%.4f,%.4f,%.4f) det=%.4f look=(%d,%d) move=(%d,%d)",
	    tag, CTimer::GetFrameCounter(), function, matrixType,
	    pos.x, pos.y, pos.z,
	    right.x, right.y, right.z, forward.x, forward.y, forward.z, up.x, up.y, up.z,
	    rr, fl, ul, rf, ru, fu, det, gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY);
}

struct W2SResult
{
	float cameraX;
	float cameraY;
	float cameraZ;
	float clipX;
	float clipY;
	float clipZ;
	float clipW;
	float ndcX;
	float ndcY;
	float ndcZ;
	float screenX;
	float screenY;
	bool valid;
};

static void
BuildGLCameraMatrices(const RwMatrix *ltm, const RwV2d &viewWindow,
                      const RwV2d &viewOffset, float nearClip, float farClip,
                      float view[16], float proj[16])
{
	RwMatrix inv;
	RwMatrix::invert(&inv, const_cast<RwMatrix*>(ltm));

	view[0] = -inv.right.x;
	view[1] = inv.right.y;
	view[2] = inv.right.z;
	view[3] = 0.0f;
	view[4] = -inv.up.x;
	view[5] = inv.up.y;
	view[6] = inv.up.z;
	view[7] = 0.0f;
	view[8] = -inv.at.x;
	view[9] = inv.at.y;
	view[10] = inv.at.z;
	view[11] = 0.0f;
	view[12] = -inv.pos.x;
	view[13] = inv.pos.y;
	view[14] = inv.pos.z;
	view[15] = 1.0f;

	const float invwx = 1.0f/viewWindow.x;
	const float invwy = 1.0f/viewWindow.y;
	const float invz = 1.0f/(farClip - nearClip);
	proj[0] = invwx;
	proj[1] = 0.0f;
	proj[2] = 0.0f;
	proj[3] = 0.0f;
	proj[4] = 0.0f;
	proj[5] = invwy;
	proj[6] = 0.0f;
	proj[7] = 0.0f;
	proj[8] = viewOffset.x*invwx;
	proj[9] = viewOffset.y*invwy;
	proj[10] = (farClip + nearClip)*invz;
	proj[11] = 1.0f;
	proj[12] = -proj[8];
	proj[13] = -proj[9];
	proj[14] = -2.0f*nearClip*farClip*invz;
	proj[15] = 0.0f;
}

static void
MulMatVec(const float m[16], const float in[4], float out[4])
{
	out[0] = m[0]*in[0] + m[4]*in[1] + m[8]*in[2] + m[12]*in[3];
	out[1] = m[1]*in[0] + m[5]*in[1] + m[9]*in[2] + m[13]*in[3];
	out[2] = m[2]*in[0] + m[6]*in[1] + m[10]*in[2] + m[14]*in[3];
	out[3] = m[3]*in[0] + m[7]*in[1] + m[11]*in[2] + m[15]*in[3];
}

static W2SResult
ProjectWorld(const CVector &world, const CVector &camPos, const CVector &camRight,
             const CVector &camUp, const CVector &camAt, const float view[16],
             const float proj[16], int rasterW, int rasterH)
{
	W2SResult r{};
	const CVector d = world - camPos;
	r.cameraX = DotProduct(d, camRight);
	r.cameraY = DotProduct(d, camUp);
	r.cameraZ = DotProduct(d, camAt);

	const float in[4] = { world.x, world.y, world.z, 1.0f };
	float eye[4];
	MulMatVec(view, in, eye);
	MulMatVec(proj, eye, &r.clipX);

	r.valid = Abs(r.clipW) > 0.000001f && rasterW > 0 && rasterH > 0;
	if(r.valid){
		r.ndcX = r.clipX/r.clipW;
		r.ndcY = r.clipY/r.clipW;
		r.ndcZ = r.clipZ/r.clipW;
		r.screenX = (r.ndcX + 1.0f)*0.5f*rasterW;
		r.screenY = (1.0f - r.ndcY)*0.5f*rasterH;
	}
	return r;
}

bool
IsLocalPlayerClump(RpClump *clump)
{
	CPed *ped = FindPlayerPed();
	return ped != nil && clump != nil && ped->GetClump() == clump;
}

bool
IsLocalPlayerAnimAssociation(const CAnimBlendAssociation *assoc)
{
	CPed *ped = FindPlayerPed();
	if(ped == nil || ped->GetClump() == nil || assoc == nil || !RpAnimBlendClumpIsInitialized(ped->GetClump()))
		return false;
	for(CAnimBlendAssociation *it = RpAnimBlendClumpGetFirstAssociation(ped->GetClump()); it; it = RpAnimBlendGetNextAssociation(it))
		if(it == assoc)
			return true;
	return false;
}

void
LogTouchMemoryLayout(size_t touchInfoSize, size_t touchArraySize,
                     const void *firstTouch, const void *lastTouch,
                     const void *guardBefore, const void *guardAfter)
{
	if(gTrace.touchLayoutLogged)
		return;
	gTrace.touchLayoutLogged = true;
	Raw("TOUCH_MEMORY_LAYOUT frame=%u sizeofTouchInfo=%u sizeofTouchInfoArray=%u "
	    "touchInfo0=%p touchInfo9=%p guardBefore=%p guardAfter=%p",
	    CTimer::GetFrameCounter(), (uint32)touchInfoSize, (uint32)touchArraySize,
	    firstTouch, lastTouch, guardBefore, guardAfter);
}

void
LogTouchIndex(const char *action, int64 fingerId, int slot, int maxSlots)
{
	Raw("TOUCH_INDEX frame=%u action=%s fingerId=%lld resolvedIndex=%d max=%d valid=%d "
	    "look=(%d,%d) move=(%d,%d)",
	    CTimer::GetFrameCounter(), action, (long long)fingerId, slot, maxSlots,
	    slot >= 0 && slot < maxSlots, gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY);
}

void
CheckTouchGuards(const char *action, uint32 beforeValue, uint32 afterValue,
                 int64 fingerId, int slot)
{
	const bool bad = beforeValue != 0x13572468u || afterValue != 0x24681357u;
	if(!bad)
		return;
	if(!gTrace.touchGuardCorrupted){
		gTrace.touchGuardCorrupted = true;
		Raw("TOUCH_GUARD_CORRUPTED frame=%u action=%s fingerId=%lld resolvedIndex=%d "
		    "before=0x%08x after=0x%08x look=(%d,%d) move=(%d,%d)",
		    CTimer::GetFrameCounter(), action, (long long)fingerId, slot,
		    beforeValue, afterValue, gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY);
		PedFirstBad("touch_guard_corrupted", CVector(0.0f, 0.0f, 1.0f), CVector(0.0f, 0.0f, 1.0f));
	}
}

static int
PedFlagBits(CPed *ped)
{
	if(ped == nil)
		return 0;
	return (ped->bIsStanding ? 1 : 0) |
	       (ped->bIsInTheAir ? 2 : 0) |
	       (ped->bIsLanding ? 4 : 0) |
	       (ped->bUsesCollision ? 8 : 0) |
	       (ped->bIsStatic ? 16 : 0) |
	       (ped->bIsPedDieAnimPlaying ? 32 : 0) |
	       (ped->Dying() ? 64 : 0) |
	       (ped->Dead() ? 128 : 0);
}

static void
LogStateField(const char *function, const char *field, int oldValue, int newValue)
{
	if(oldValue == newValue)
		return;
	Raw("PED_STATE_CHANGE frame=%u function=%s lookX=%d lookY=%d moveX=%d moveY=%d "
	    "field=%s old=%d new=%d",
	    CTimer::GetFrameCounter(), function, gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY,
	    field, oldValue, newValue);
	gTrace.pedSnapshotBudget = Max(gTrace.pedSnapshotBudget, 6u);
}

void
LogLocalPedState(const char *function, CPed *ped)
{
	if(ped == nil || ped != FindPlayerPed())
		return;
	BeginFrame(CTimer::GetFrameCounter());
	const int health = (int)ped->m_fHealth;
	const int armour = (int)ped->m_fArmour;
	const int flags = PedFlagBits(ped);
	if(gTrace.prevDetailedPedState != -1){
		LogStateField(function, "m_nPedState", gTrace.prevDetailedPedState, ped->m_nPedState);
		LogStateField(function, "m_nLastPedState", gTrace.prevLastPedState, ped->m_nLastPedState);
		LogStateField(function, "m_nMoveState", gTrace.prevMoveState, ped->m_nMoveState);
		LogStateField(function, "m_nStoredMoveState", gTrace.prevStoredMoveState, ped->m_nStoredMoveState);
		LogStateField(function, "m_nWaitState", gTrace.prevWaitState, ped->m_nWaitState);
		LogStateField(function, "m_nWaitTimer", gTrace.prevWaitTimer, (int)ped->m_nWaitTimer);
		LogStateField(function, "m_nPedType", gTrace.prevPedType, (int)ped->m_nPedType);
		LogStateField(function, "health", gTrace.prevHealth, health);
		LogStateField(function, "armour", gTrace.prevArmour, armour);
		LogStateField(function, "pedFlags", gTrace.prevPedFlags, flags);
	}
	gTrace.prevDetailedPedState = ped->m_nPedState;
	gTrace.prevLastPedState = ped->m_nLastPedState;
	gTrace.prevMoveState = ped->m_nMoveState;
	gTrace.prevStoredMoveState = ped->m_nStoredMoveState;
	gTrace.prevWaitState = ped->m_nWaitState;
	gTrace.prevWaitTimer = (int)ped->m_nWaitTimer;
	gTrace.prevPedType = (int)ped->m_nPedType;
	gTrace.prevHealth = health;
	gTrace.prevArmour = armour;
	gTrace.prevPedFlags = flags;

	if(ShouldTracePed() && gTrace.lastPedStateFrame != gTrace.frame){
		gTrace.lastPedStateFrame = gTrace.frame;
		Raw("PED_STATE_SNAPSHOT frame=%u function=%s ped=%p pedState=%d lastPedState=%d "
		    "moveState=%d storedMoveState=%d waitState=%d waitTimer=%u pedType=%u "
		    "health=%.2f armour=%.2f isDead=%d isDying=%d isInTheAir=%d isLanding=%d "
		    "isStanding=%d usesCollision=%d isStatic=%d isPedDieAnimPlaying=%d",
		    gTrace.frame, function, ped, ped->m_nPedState, ped->m_nLastPedState,
		    ped->m_nMoveState, ped->m_nStoredMoveState, ped->m_nWaitState, ped->m_nWaitTimer,
		    ped->m_nPedType, ped->m_fHealth, ped->m_fArmour, ped->Dead(), ped->Dying(),
		    ped->bIsInTheAir, ped->bIsLanding, ped->bIsStanding, ped->bUsesCollision,
		    ped->bIsStatic, ped->bIsPedDieAnimPlaying);
	}
}

static void
DumpAnimAssociations(const char *function, RpClump *clump)
{
	if(clump == nil || !RpAnimBlendClumpIsInitialized(clump))
		return;
	if(gTrace.lastAnimDumpFrame == gTrace.frame && strstr(function, "ANIM_UPDATE") == nil)
		return;
	gTrace.lastAnimDumpFrame = gTrace.frame;
	for(CAnimBlendAssociation *assoc = RpAnimBlendClumpGetFirstAssociation(clump); assoc; assoc = RpAnimBlendGetNextAssociation(assoc)){
		const char *name = assoc->hierarchy ? assoc->hierarchy->name : "nil";
		const float total = assoc->hierarchy ? assoc->hierarchy->totalLength : 0.0f;
		Raw("ANIM_ASSOC frame=%u function=%s associationPointer=%p hierarchyPointer=%p "
		    "groupId=%d animationId=%d animationName=%s blendAmount=%.4f blendDelta=%.4f "
		    "currentTime=%.4f totalLength=%.4f speed=%.4f flags=0x%x running=%d partial=%d "
		    "repeat=%d deleteWhenFadedOut=%d fadeOutWhenDone=%d movement=%d",
		    gTrace.frame, function, assoc, assoc->hierarchy, assoc->groupId, assoc->animId,
		    name, assoc->blendAmount, assoc->blendDelta, assoc->currentTime, total,
		    assoc->speed, assoc->flags, assoc->IsRunning(), assoc->IsPartial(),
		    assoc->IsRepeating(), !!(assoc->flags & ASSOC_DELETEFADEDOUT),
		    !!(assoc->flags & ASSOC_FADEOUTWHENDONE), assoc->IsMovement());
	}
}

void
LogLocalPedTransform(const char *function, CPed *ped)
{
	if(ped == nil || ped != FindPlayerPed())
		return;
	BeginFrame(CTimer::GetFrameCounter());
	LogLocalPedState(function, ped);
	if(!ShouldTracePed())
		return;
	if(gTrace.lastPedTransformFrame == gTrace.frame)
		return;
	gTrace.lastPedTransformFrame = gTrace.frame;
	if(gTrace.pedSnapshotBudget > 0)
		--gTrace.pedSnapshotBudget;

	const CMatrix &m = ped->GetMatrix();
	const CVector entityRight = m.GetRight();
	const CVector entityForward = m.GetForward();
	const CVector entityUp = m.GetUp();
	const CVector entityPos = m.GetPosition();

	CVector rootRight(0.0f, 0.0f, 0.0f);
	CVector rootForward(0.0f, 0.0f, 0.0f);
	CVector rootUp(0.0f, 0.0f, 1.0f);
	CVector rootPos(0.0f, 0.0f, 0.0f);
	CVector rootLtmPos(0.0f, 0.0f, 0.0f);
	RpClump *clump = ped->GetClump();
	RwFrame *root = clump ? RpClumpGetFrame(clump) : nil;
	RwMatrix *rootMatrix = root ? RwFrameGetMatrix(root) : nil;
	RwMatrix *rootLtm = root ? RwFrameGetLTM(root) : nil;
	if(rootMatrix){
		rootRight = Vec(RwMatrixGetRight(rootMatrix));
		rootForward = Vec(RwMatrixGetAt(rootMatrix));
		rootUp = Vec(RwMatrixGetUp(rootMatrix));
		rootPos = Vec(RwMatrixGetPos(rootMatrix));
	}
	if(rootLtm)
		rootLtmPos = Vec(RwMatrixGetPos(rootLtm));
	const CVector rootDelta = rootLtmPos - entityPos;

	Raw("PED_TRANSFORM_TRACE frame=%u function=%s ped=%p pedState=%d moveState=%d "
	    "entityPos=(%.4f,%.4f,%.4f) entityRight=(%.4f,%.4f,%.4f) "
	    "entityForward=(%.4f,%.4f,%.4f) entityUp=(%.4f,%.4f,%.4f) rwClump=%p rootFrame=%p "
	    "rootPos=(%.4f,%.4f,%.4f) rootLtmPos=(%.4f,%.4f,%.4f) "
	    "rootDelta=(%.4f,%.4f,%.4f) rootRight=(%.4f,%.4f,%.4f) "
	    "rootForward=(%.4f,%.4f,%.4f) rootUp=(%.4f,%.4f,%.4f) look=(%d,%d) move=(%d,%d)",
	    gTrace.frame, function, ped, ped->m_nPedState, ped->m_nMoveState,
	    entityPos.x, entityPos.y, entityPos.z, entityRight.x, entityRight.y, entityRight.z,
	    entityForward.x, entityForward.y, entityForward.z, entityUp.x, entityUp.y, entityUp.z,
	    clump, root, rootPos.x, rootPos.y, rootPos.z, rootLtmPos.x, rootLtmPos.y, rootLtmPos.z,
	    rootDelta.x, rootDelta.y, rootDelta.z, rootRight.x, rootRight.y, rootRight.z,
	    rootForward.x, rootForward.y, rootForward.z, rootUp.x, rootUp.y, rootUp.z,
	    gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY);
	LogMatrix("PED_MATRIX_TRACE", function, "entity", entityRight, entityForward, entityUp, entityPos);
	if(rootMatrix)
		LogMatrix("PED_MATRIX_TRACE", function, "rootFrame", rootRight, rootForward, rootUp, rootPos);

	const bool entityBad = EntityMatrixLooksBad(entityRight, entityForward, entityUp, entityPos);
	const bool rootBad = rootMatrix && MatrixBasisLooksBad(rootRight, rootForward, rootUp, rootPos);
	if(entityBad)
		PedFirstBad("entity_matrix_bad", entityUp, rootUp);
	else if(rootBad)
		PedFirstBad("root_frame_matrix_bad", entityUp, rootUp);

	if(clump){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(clump);
		static const struct { int node; const char *name; } nodes[] = {
			{ PED_MID, "pelvis" },
			{ PED_HEAD, "head" },
			{ PED_FOOTL, "leftFoot" },
			{ PED_FOOTR, "rightFoot" },
			{ PED_NECK, "neck" },
		};
		if(hier){
			for(const auto &node : nodes){
				const int32 idx = RpHAnimIDGetIndex(hier, ConvertPedNode2BoneTag(node.node));
				if(idx < 0)
					continue;
				RwMatrix *bm = &RpHAnimHierarchyGetMatrixArray(hier)[idx];
				const CVector br = Vec(RwMatrixGetRight(bm));
				const CVector bf = Vec(RwMatrixGetAt(bm));
				const CVector bu = Vec(RwMatrixGetUp(bm));
				const CVector bp = Vec(RwMatrixGetPos(bm));
				Raw("PED_BONE_SNAPSHOT frame=%u function=%s bone=%s position=(%.4f,%.4f,%.4f) "
				    "right=(%.4f,%.4f,%.4f) forward=(%.4f,%.4f,%.4f) up=(%.4f,%.4f,%.4f)",
				    gTrace.frame, function, node.name, bp.x, bp.y, bp.z,
				    br.x, br.y, br.z, bf.x, bf.y, bf.z, bu.x, bu.y, bu.z);
				if(MatrixBasisLooksBad(br, bf, bu, bp))
					PedFirstBad("bone_matrix_bad", entityUp, rootUp);
			}
		}
		DumpAnimAssociations(function, clump);
	}
}

void
LogFollowPedCamera(const char *function, const CVector &cameraTarget,
                   const CVector &cameraTargetForFudge, const CVector &cameraSource,
                   const CVector &cameraFront, const CVector &cameraUp,
                   float alpha, float beta, float fov, float aspect,
                   const void *target, int mode)
{
	BeginFrame(CTimer::GetFrameCounter());
	if(gTrace.lastFollowPedCameraFrame == gTrace.frame)
		return;
	if(!IsLookActive() && gTrace.pedSnapshotBudget == 0 && (gTrace.frame % 30) != 0)
		return;
	gTrace.lastFollowPedCameraFrame = gTrace.frame;

	CPed *ped = FindPlayerPed();
	if(ped == nil)
		return;

	CVector front = cameraFront;
	if(front.MagnitudeSqr() > 0.0f)
		front.Normalise();
	CVector up = cameraUp;
	if(up.MagnitudeSqr() > 0.0f)
		up.Normalise();
	CVector cameraRight = CrossProduct(front, up);
	if(cameraRight.MagnitudeSqr() > 0.0f)
		cameraRight.Normalise();
	const CVector cameraLeft = -cameraRight;
	const CVector entityPos = ped->GetPosition();
	const CVector targetDelta = cameraTargetForFudge - cameraTarget;
	const CVector entityTargetDelta = entityPos - cameraTargetForFudge;

	CVector rootLtmPos(0.0f, 0.0f, 0.0f);
	RpClump *clump = ped->GetClump();
	RwFrame *root = clump ? RpClumpGetFrame(clump) : nil;
	RwMatrix *rootLtm = root ? RwFrameGetLTM(root) : nil;
	if(rootLtm)
		rootLtmPos = Vec(RwMatrixGetPos(rootLtm));
	const CVector rootDelta = rootLtmPos - entityPos;

	CVector pelvisPos(0.0f, 0.0f, 0.0f);
	bool hasPelvis = false;
	if(clump){
		RpHAnimHierarchy *hier = GetAnimHierarchyFromSkinClump(clump);
		if(hier){
			const int32 idx = RpHAnimIDGetIndex(hier, ConvertPedNode2BoneTag(PED_MID));
			if(idx >= 0){
				pelvisPos = Vec(RwMatrixGetPos(&RpHAnimHierarchyGetMatrixArray(hier)[idx]));
				hasPelvis = true;
			}
		}
	}

	Raw("FOLLOWPED_CAMERA_TRACE frame=%u function=%s mode=%d target=%p ped=%p "
	    "cameraTarget=(%.4f,%.4f,%.4f) cameraTargetForFudge=(%.4f,%.4f,%.4f) "
	    "targetDelta=(%.4f,%.4f,%.4f) source=(%.4f,%.4f,%.4f) "
	    "front=(%.4f,%.4f,%.4f) up=(%.4f,%.4f,%.4f) right=(%.4f,%.4f,%.4f) "
	    "entityPos=(%.4f,%.4f,%.4f) entityTargetDelta=(%.4f,%.4f,%.4f) "
	    "rootLtmPos=(%.4f,%.4f,%.4f) rootDelta=(%.4f,%.4f,%.4f) "
	    "rootDeltaRight=%.4f rootDeltaLeft=%.4f rootDeltaFront=%.4f rootDeltaUp=%.4f "
	    "pelvisAvailable=%d pelvisPos=(%.4f,%.4f,%.4f) alpha=%.4f beta=%.4f fov=%.4f aspect=%.4f drawAspect=%.4f "
	    "look=(%d,%d) move=(%d,%d)",
	    gTrace.frame, function, mode, target, ped,
	    cameraTarget.x, cameraTarget.y, cameraTarget.z,
	    cameraTargetForFudge.x, cameraTargetForFudge.y, cameraTargetForFudge.z,
	    targetDelta.x, targetDelta.y, targetDelta.z,
	    cameraSource.x, cameraSource.y, cameraSource.z,
	    front.x, front.y, front.z, up.x, up.y, up.z,
	    cameraRight.x, cameraRight.y, cameraRight.z,
	    entityPos.x, entityPos.y, entityPos.z,
	    entityTargetDelta.x, entityTargetDelta.y, entityTargetDelta.z,
	    rootLtmPos.x, rootLtmPos.y, rootLtmPos.z,
	    rootDelta.x, rootDelta.y, rootDelta.z,
	    DotProduct(rootDelta, cameraRight), DotProduct(rootDelta, cameraLeft),
	    DotProduct(rootDelta, front), DotProduct(rootDelta, up),
	    hasPelvis, pelvisPos.x, pelvisPos.y, pelvisPos.z,
	    alpha, beta, fov, aspect, CDraw::CalculateAspectRatio(),
	    gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY);

	LogLocalPedTransform(function, ped);
}

static void
LogW2S(const char *function, const char *label, const CVector &world,
       const W2SResult &r)
{
	Raw("POST_CAMERA_W2S frame=%u function=%s label=%s "
	    "world=(%.4f,%.4f,%.4f) camera=(%.4f,%.4f,%.4f) "
	    "clip=(%.6f,%.6f,%.6f,%.6f) ndc=(%.6f,%.6f,%.6f) "
	    "screen=(%.2f,%.2f) valid=%d",
	    gTrace.frame, function, label,
	    world.x, world.y, world.z,
	    r.cameraX, r.cameraY, r.cameraZ,
	    r.clipX, r.clipY, r.clipZ, r.clipW,
	    r.ndcX, r.ndcY, r.ndcZ,
	    r.screenX, r.screenY, r.valid);
}

void
LogPostCameraProcess(const char *function, CCamera &camera)
{
	BeginFrame(CTimer::GetFrameCounter());
	if(gTrace.lastPostCameraFrame == gTrace.frame)
		return;
	if(!IsLookActive() && gTrace.pedSnapshotBudget == 0 && (gTrace.frame % 30) != 0)
		return;
	gTrace.lastPostCameraFrame = gTrace.frame;

	CPed *ped = FindPlayerPed();
	if(ped == nil || camera.ActiveCam >= 3)
		return;

	const CCam &active = camera.Cams[camera.ActiveCam];
	if(active.Mode != CCam::MODE_FOLLOWPED || active.CamTargetEntity != ped)
		return;

	RwCamera *rwCamera = camera.m_pRwCamera;
	RwFrame *frame = rwCamera ? RwCameraGetFrame(rwCamera) : nil;
	RwMatrix *rwMatrix = frame ? RwFrameGetMatrix(frame) : nil;
	RwMatrix *rwLtm = frame ? RwFrameGetLTM(frame) : nil;
	if(rwCamera == nil || rwMatrix == nil || rwLtm == nil)
		return;

	const CVector camPos = camera.GetPosition();
	const CVector camRight = camera.GetRight();
	const CVector camFront = camera.GetForward();
	const CVector camUp = camera.GetUp();
	const CVector camTarget = active.m_cvecTargetCoorsForFudgeInter;
	const CVector rwPos = Vec(RwMatrixGetPos(rwMatrix));
	const CVector rwRight = Vec(RwMatrixGetRight(rwMatrix));
	const CVector rwAt = Vec(RwMatrixGetAt(rwMatrix));
	const CVector rwUp = Vec(RwMatrixGetUp(rwMatrix));
	const CVector rwLtmPos = Vec(RwMatrixGetPos(rwLtm));
	const CVector rwLtmRight = Vec(RwMatrixGetRight(rwLtm));
	const CVector rwLtmAt = Vec(RwMatrixGetAt(rwLtm));
	const CVector rwLtmUp = Vec(RwMatrixGetUp(rwLtm));

	const RwV2d *viewWindowPtr = RwCameraGetViewWindow(rwCamera);
	const RwV2d *viewOffsetPtr = RwCameraGetViewOffset(rwCamera);
	const RwV2d viewWindow = viewWindowPtr ? *viewWindowPtr : RwV2d{ 0.0f, 0.0f };
	const RwV2d viewOffset = viewOffsetPtr ? *viewOffsetPtr : RwV2d{ 0.0f, 0.0f };
	const float nearClip = RwCameraGetNearClipPlane(rwCamera);
	const float farClip = RwCameraGetFarClipPlane(rwCamera);
	RwRaster *raster = RwCameraGetRaster(rwCamera);
	RwRaster *zRaster = RwCameraGetZRaster(rwCamera);
	const int rasterW = raster ? RwRasterGetWidth(raster) : 0;
	const int rasterH = raster ? RwRasterGetHeight(raster) : 0;
	const int zRasterW = zRaster ? RwRasterGetWidth(zRaster) : 0;
	const int zRasterH = zRaster ? RwRasterGetHeight(zRaster) : 0;

	Raw("POST_CAMERA_TRACE frame=%u function=%s mode=%d activeCam=%d "
	    "cameraSource=(%.4f,%.4f,%.4f) cameraFront=(%.4f,%.4f,%.4f) "
	    "cameraUp=(%.4f,%.4f,%.4f) cameraRight=(%.4f,%.4f,%.4f) "
	    "cameraTarget=(%.4f,%.4f,%.4f) pedPosition=(%.4f,%.4f,%.4f) "
	    "rwFramePos=(%.4f,%.4f,%.4f) rwFrameRight=(%.4f,%.4f,%.4f) "
	    "rwFrameUp=(%.4f,%.4f,%.4f) rwFrameAt=(%.4f,%.4f,%.4f) "
	    "rwLtmPos=(%.4f,%.4f,%.4f) rwLtmRight=(%.4f,%.4f,%.4f) "
	    "rwLtmUp=(%.4f,%.4f,%.4f) rwLtmAt=(%.4f,%.4f,%.4f) "
	    "viewWindow=(%.6f,%.6f) viewOffset=(%.6f,%.6f) near=%.6f far=%.6f "
	    "raster=%dx%d zRaster=%dx%d",
	    gTrace.frame, function, active.Mode, camera.ActiveCam,
	    camPos.x, camPos.y, camPos.z,
	    camFront.x, camFront.y, camFront.z,
	    camUp.x, camUp.y, camUp.z,
	    camRight.x, camRight.y, camRight.z,
	    camTarget.x, camTarget.y, camTarget.z,
	    ped->GetPosition().x, ped->GetPosition().y, ped->GetPosition().z,
	    rwPos.x, rwPos.y, rwPos.z,
	    rwRight.x, rwRight.y, rwRight.z,
	    rwUp.x, rwUp.y, rwUp.z,
	    rwAt.x, rwAt.y, rwAt.z,
	    rwLtmPos.x, rwLtmPos.y, rwLtmPos.z,
	    rwLtmRight.x, rwLtmRight.y, rwLtmRight.z,
	    rwLtmUp.x, rwLtmUp.y, rwLtmUp.z,
	    rwLtmAt.x, rwLtmAt.y, rwLtmAt.z,
	    viewWindow.x, viewWindow.y, viewOffset.x, viewOffset.y,
	    nearClip, farClip, rasterW, rasterH, zRasterW, zRasterH);

	Raw("POST_CAMERA_MATRIX_COMPARE frame=%u function=%s "
	    "deltaPos=(%.6f,%.6f,%.6f) deltaRight=(%.6f,%.6f,%.6f) "
	    "deltaUp=(%.6f,%.6f,%.6f) deltaAt=(%.6f,%.6f,%.6f)",
	    gTrace.frame, function,
	    rwLtmPos.x - camPos.x, rwLtmPos.y - camPos.y, rwLtmPos.z - camPos.z,
	    rwLtmRight.x - camRight.x, rwLtmRight.y - camRight.y, rwLtmRight.z - camRight.z,
	    rwLtmUp.x - camUp.x, rwLtmUp.y - camUp.y, rwLtmUp.z - camUp.z,
	    rwLtmAt.x - camFront.x, rwLtmAt.y - camFront.y, rwLtmAt.z - camFront.z);

	if(viewWindow.x == 0.0f || viewWindow.y == 0.0f || nearClip == farClip)
		return;

	float view[16];
	float proj[16];
	BuildGLCameraMatrices(rwLtm, viewWindow, viewOffset, nearClip, farClip, view, proj);
	Raw("POST_CAMERA_VIEW_MATRIX frame=%u function=%s "
	    "P00=%.6f P01=%.6f P02=%.6f P03=%.6f "
	    "P10=%.6f P11=%.6f P12=%.6f P13=%.6f "
	    "P20=%.6f P21=%.6f P22=%.6f P23=%.6f "
	    "P30=%.6f P31=%.6f P32=%.6f P33=%.6f",
	    gTrace.frame, function,
	    view[0], view[4], view[8], view[12],
	    view[1], view[5], view[9], view[13],
	    view[2], view[6], view[10], view[14],
	    view[3], view[7], view[11], view[15]);
	Raw("POST_CAMERA_PROJ_MATRIX frame=%u function=%s "
	    "P00=%.6f P01=%.6f P02=%.6f P03=%.6f "
	    "P10=%.6f P11=%.6f P12=%.6f P13=%.6f "
	    "P20=%.6f P21=%.6f P22=%.6f P23=%.6f "
	    "P30=%.6f P31=%.6f P32=%.6f P33=%.6f",
	    gTrace.frame, function,
	    proj[0], proj[4], proj[8], proj[12],
	    proj[1], proj[5], proj[9], proj[13],
	    proj[2], proj[6], proj[10], proj[14],
	    proj[3], proj[7], proj[11], proj[15]);

	LogW2S(function, "pedPosition", ped->GetPosition(),
	       ProjectWorld(ped->GetPosition(), rwLtmPos, rwLtmRight, rwLtmUp, rwLtmAt,
	                    view, proj, rasterW, rasterH));
	LogW2S(function, "cameraTarget", camTarget,
	       ProjectWorld(camTarget, rwLtmPos, rwLtmRight, rwLtmUp, rwLtmAt,
	                    view, proj, rasterW, rasterH));
}

void
LogAnimRequest(const char *function, RpClump *clump, int groupId, int animId,
               float blendDelta, const CAnimBlendAssociation *result)
{
	if(!IsLocalPlayerClump(clump))
		return;
	BeginFrame(CTimer::GetFrameCounter());
	if(groupId < 0 || groupId >= NUM_ANIM_ASSOC_GROUPS || animId < 0 || result == nil)
		Raw("INVALID_ANIM_REQUEST frame=%u caller=%s groupId=%d animId=%d result=%p look=(%d,%d) move=(%d,%d)",
		    gTrace.frame, function, groupId, animId, result, gTrace.lookX, gTrace.lookY, gTrace.moveX, gTrace.moveY);
	Raw("ANIM_START frame=%u caller/function=%s group=%d animation=%d blendDelta=%.4f "
	    "pedState=%d moveState=%d look=(%d,%d) move=(%d,%d) association=%p",
	    gTrace.frame, function, groupId, animId, blendDelta,
	    gTrace.prevDetailedPedState, gTrace.prevMoveState, gTrace.lookX, gTrace.lookY,
	    gTrace.moveX, gTrace.moveY, result);
	if(IsLookActive() || gTrace.firstLookLogged){
		gTrace.pedSnapshotBudget = Max(gTrace.pedSnapshotBudget, 8u);
		CPed *ped = FindPlayerPed();
		if(ped)
			LogLocalPedTransform(function, ped);
	}
}

void
LogAnimAssociationEvent(const char *function, const CAnimBlendAssociation *assoc,
                        float valueA, float valueB)
{
	if(!IsLocalPlayerAnimAssociation(assoc))
		return;
	BeginFrame(CTimer::GetFrameCounter());
	const char *name = assoc->hierarchy ? assoc->hierarchy->name : "nil";
	Raw("ANIM_CALLBACK frame=%u function=%s association=%p animation=%s group=%d animId=%d "
	    "valueA=%.4f valueB=%.4f pedStateBefore=%d moveState=%d look=(%d,%d) move=(%d,%d) flags=0x%x",
	    gTrace.frame, function, assoc, name, assoc->groupId, assoc->animId, valueA, valueB,
	    gTrace.prevDetailedPedState, gTrace.prevMoveState, gTrace.lookX, gTrace.lookY,
	    gTrace.moveX, gTrace.moveY, assoc->flags);
	gTrace.pedSnapshotBudget = Max(gTrace.pedSnapshotBudget, 6u);
}

void
LogAnimUpdate(const char *phase, RpClump *clump, float timeDelta, bool doRender)
{
	if(!IsLocalPlayerClump(clump))
		return;
	BeginFrame(CTimer::GetFrameCounter());
	if(!ShouldTracePed())
		return;
	Raw("%s frame=%u clump=%p timeDelta=%.6f doRender=%d look=(%d,%d) move=(%d,%d)",
	    phase, gTrace.frame, clump, timeDelta, doRender, gTrace.lookX, gTrace.lookY,
	    gTrace.moveX, gTrace.moveY);
	CPed *ped = FindPlayerPed();
	if(ped)
		LogLocalPedTransform(phase, ped);
	DumpAnimAssociations(phase, clump);
}
#else
void LogNativeBuildMarker(void) {}
void Heartbeat(const char*) {}
void LogCameraReqSource(const char*, int16, int16, int16, int, int16, int16, int16, int16, int, int, int, int, const char*) {}
void LogCameraState(const char*, int16, int16, int, const void*, bool, int, int, int) {}
void LogTouchState(int16, int16, int16, int16, int, int, bool) {}
void LogLookFirstNonZero(int16, int16, int16, int16, int, int, bool, float, float, float, float, bool, float, float, float, float, int16, int16, int16, int, bool, const void*, const void*, int, int, int) {}
void LogLookReturn(const char*, int16, int16, int16, int16, int16, int, int, int16, int16, int) {}
void LogWalkReturn(const char*, int16, int16, int16, int16, int16, int) {}
void LogLookConsumer(const char*, float, float, int16) {}
void LogPlayerMovement(const char*, float, float, int, int, float, bool) {}
void MarkPlayerAdded(void) {}
void MarkPlayerPreRendered(void) {}
void MarkPlayerRendered(void) {}
void LogRenderSummary(const char*, bool, bool, bool, int, const void*, int, int, int16) {}
bool IsLookActive(void) { return false; }
int16 LastLookX(void) { return 0; }
int16 LastLookY(void) { return 0; }
int16 LastMoveX(void) { return 0; }
int16 LastMoveY(void) { return 0; }
bool IsLocalPlayerClump(RpClump*) { return false; }
bool IsLocalPlayerAnimAssociation(const CAnimBlendAssociation*) { return false; }
void LogTouchMemoryLayout(size_t, size_t, const void*, const void*, const void*, const void*) {}
void LogTouchIndex(const char*, int64, int, int) {}
void CheckTouchGuards(const char*, uint32, uint32, int64, int) {}
void LogLocalPedState(const char*, CPed*) {}
void LogLocalPedTransform(const char*, CPed*) {}
void LogFollowPedCamera(const char*, const CVector&, const CVector&, const CVector&,
                        const CVector&, const CVector&, float, float, float, float,
                        const void*, int) {}
void LogPostCameraProcess(const char*, CCamera&) {}
void LogAnimRequest(const char*, RpClump*, int, int, float, const CAnimBlendAssociation*) {}
void LogAnimAssociationEvent(const char*, const CAnimBlendAssociation*, float, float) {}
void LogAnimUpdate(const char*, RpClump*, float, bool) {}
#endif
}
