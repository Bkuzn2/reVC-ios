#pragma once

#include <cstddef>

#include "common.h"

class CAnimBlendAssociation;
class CCamera;
class CPed;

namespace RevcTrace
{
void LogNativeBuildMarker(void);
void Heartbeat(const char *function);
void LogCameraReqSource(const char *function, int16 oldReqMode, int16 newReqMode,
                        int16 currentMode, int activeCam, int16 lookX, int16 lookY,
                        int16 moveX, int16 moveY, int cameraButton, int targetButton,
                        int aimButton, int weapon, const char *targetType);
void LogCameraState(const char *function, int16 reqMode, int16 mode, int activeCam,
                    const void *target, bool firstPerson, int disableFlags,
                    int pedVisible, int pedState);
void LogTouchState(int16 moveX, int16 moveY, int16 lookX, int16 lookY,
                   int moveFinger, int lookFinger, bool moveFingerPressed);
void LogLookFirstNonZero(int16 lookX, int16 lookY, int16 moveX, int16 moveY,
                         int moveFinger, int lookFinger,
                         bool touch0Pressed, float touch0X, float touch0Y, float touch0Dx, float touch0Dy,
                         bool touch1Pressed, float touch1X, float touch1Y, float touch1Dx, float touch1Dy,
                         int16 leftStickX, int16 leftStickY, int16 cameraMode, int activeCam,
                         bool firstPerson, const void *cameraTarget, const void *ped,
                         int pedVisible, int pedState, int disableFlags);
void LogLookReturn(const char *function, int16 value, int16 touchAxis, int16 otherTouchAxis,
                   int16 moveX, int16 moveY, int moveFinger, int lookFinger,
                   int16 leftStickX, int16 leftStickY, int disableFlags);
void LogWalkReturn(const char *function, int16 value, int16 touchAxis, int16 otherTouchAxis,
                   int16 leftStickX, int16 leftStickY, int disableFlags);
void LogLookConsumer(const char *function, float inputX, float inputY, int16 modeBefore);
void LogPlayerMovement(const char *function, float inputX, float inputY, int disableFlags,
                       int pedState, float moveSpeed, bool applied);
void MarkPlayerAdded(void);
void MarkPlayerPreRendered(void);
void MarkPlayerRendered(void);
void LogRenderSummary(const char *function, bool addedToRenderList, bool preRenderCalled,
                      bool renderCalled, int visibility, const void *rwObject, int pedVisible,
                      int alpha, int16 cameraMode);
bool IsLookActive(void);
int16 LastLookX(void);
int16 LastLookY(void);
int16 LastMoveX(void);
int16 LastMoveY(void);
bool IsLocalPlayerClump(RpClump *clump);
bool IsLocalPlayerAnimAssociation(const CAnimBlendAssociation *assoc);
void LogTouchMemoryLayout(size_t touchInfoSize, size_t touchArraySize,
                          const void *firstTouch, const void *lastTouch,
                          const void *guardBefore, const void *guardAfter);
void LogTouchIndex(const char *action, int64 fingerId, int slot, int maxSlots);
void CheckTouchGuards(const char *action, uint32 beforeValue, uint32 afterValue,
                      int64 fingerId, int slot);
void LogLocalPedState(const char *function, CPed *ped);
void LogLocalPedTransform(const char *function, CPed *ped);
void LogFollowPedCamera(const char *function, const CVector &cameraTarget,
                        const CVector &cameraTargetForFudge, const CVector &cameraSource,
                        const CVector &cameraFront, const CVector &cameraUp,
                        float alpha, float beta, float fov, float aspect,
                        const void *target, int mode);
void LogPostCameraProcess(const char *function, CCamera &camera);
void LogAnimRequest(const char *function, RpClump *clump, int groupId, int animId,
                    float blendDelta, const CAnimBlendAssociation *result);
void LogAnimAssociationEvent(const char *function, const CAnimBlendAssociation *assoc,
                             float valueA, float valueB);
void LogAnimUpdate(const char *phase, RpClump *clump, float timeDelta, bool doRender);
}
