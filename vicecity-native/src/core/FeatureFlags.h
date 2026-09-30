#pragma once

#ifndef REVC_MP_ONLY
#define REVC_MP_ONLY 1
#endif

struct FeatureFlags {
	bool EnableMPOnlyMode = REVC_MP_ONLY != 0;
	bool DisableSingleplayerScripts = REVC_MP_ONLY != 0;
	bool DisableSaveLoad = REVC_MP_ONLY != 0;
	bool DisableLocalMoney = REVC_MP_ONLY != 0;
	bool DisableLocalWanted = REVC_MP_ONLY != 0;
	bool DisableLocalPickups = REVC_MP_ONLY != 0;
	bool DisableLocalMissions = REVC_MP_ONLY != 0;
	bool DisableLocalSpawn = REVC_MP_ONLY != 0;
	bool ServerAuthoritativeHUD = REVC_MP_ONLY != 0;
	bool ServerAuthoritativeWeather = REVC_MP_ONLY != 0;
	bool ServerAuthoritativeTime = REVC_MP_ONLY != 0;
	bool DisableSPPopulationIfServerControlled = REVC_MP_ONLY != 0;
	bool EnablePerformanceCounters = false;
	bool EnableRenderStateCache = false;
	bool EnableFrameAllocator = false;
	bool EnableEntityUpdateThrottling = false;
	bool EnableNetworkRateLimits = true;
	bool EnableTextureCache = false;
	bool EnableMPDebugOverlay = false;
	bool EnableDebugOverlay = false;
#ifdef MASTER
	bool EnableSafeResourceValidation = false;
	bool EnableDebugLogging = false;
#else
	bool EnableSafeResourceValidation = false;
	bool EnableDebugLogging = false;
#endif
	bool EnableNetworkPacketLogging = false;
	bool EnableSynchronousLogFlush = false;
	bool EnablePerformanceCsvDump = false;
	const char *PerformanceCsvPath = 0;
	unsigned int PerformanceCsvIntervalFrames = 1;
};

extern FeatureFlags gFeatureFlags;

void LoadFeatureFlags(void);
