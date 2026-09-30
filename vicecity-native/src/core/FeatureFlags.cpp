#include "config.h"
#include "FeatureFlags.h"

#include <stdlib.h>
#include <string.h>

FeatureFlags gFeatureFlags;

static bool
ParseBoolEnv(const char *name, bool fallback)
{
	const char *value = getenv(name);
	if(value == 0 || value[0] == '\0')
		return fallback;
	if(strcmp(value, "0") == 0 || strcmp(value, "false") == 0 || strcmp(value, "FALSE") == 0 ||
	   strcmp(value, "off") == 0 || strcmp(value, "OFF") == 0 || strcmp(value, "no") == 0 ||
	   strcmp(value, "NO") == 0)
		return false;
	return true;
}

static unsigned int
ParseUIntEnv(const char *name, unsigned int fallback)
{
	const char *value = getenv(name);
	if(value == 0 || value[0] == '\0')
		return fallback;
	const unsigned long parsed = strtoul(value, 0, 10);
	return parsed == 0 ? fallback : (unsigned int)parsed;
}

void
LoadFeatureFlags(void)
{
#ifdef MASTER
	gFeatureFlags.EnableDebugLogging = false;
	gFeatureFlags.EnableSafeResourceValidation = false;
#endif

#if REVC_MP_ONLY
	gFeatureFlags.EnableMPOnlyMode = true;
	gFeatureFlags.DisableSingleplayerScripts = true;
	gFeatureFlags.DisableSaveLoad = true;
	gFeatureFlags.DisableLocalMoney = true;
	gFeatureFlags.DisableLocalWanted = true;
	gFeatureFlags.DisableLocalPickups = true;
	gFeatureFlags.DisableLocalMissions = true;
	gFeatureFlags.DisableLocalSpawn = true;
	gFeatureFlags.ServerAuthoritativeHUD = true;
	gFeatureFlags.ServerAuthoritativeWeather = true;
	gFeatureFlags.ServerAuthoritativeTime = true;
	gFeatureFlags.DisableSPPopulationIfServerControlled = true;
#else
	gFeatureFlags.EnableMPOnlyMode =
	    ParseBoolEnv("REVC_ENABLE_MP_ONLY_MODE", gFeatureFlags.EnableMPOnlyMode);
	gFeatureFlags.DisableSingleplayerScripts =
	    ParseBoolEnv("REVC_DISABLE_SINGLEPLAYER_SCRIPTS", gFeatureFlags.DisableSingleplayerScripts);
	gFeatureFlags.DisableSaveLoad =
	    ParseBoolEnv("REVC_DISABLE_SAVE_LOAD", gFeatureFlags.DisableSaveLoad);
	gFeatureFlags.DisableLocalMoney =
	    ParseBoolEnv("REVC_DISABLE_LOCAL_MONEY", gFeatureFlags.DisableLocalMoney);
	gFeatureFlags.DisableLocalWanted =
	    ParseBoolEnv("REVC_DISABLE_LOCAL_WANTED", gFeatureFlags.DisableLocalWanted);
	gFeatureFlags.DisableLocalPickups =
	    ParseBoolEnv("REVC_DISABLE_LOCAL_PICKUPS", gFeatureFlags.DisableLocalPickups);
	gFeatureFlags.DisableLocalMissions =
	    ParseBoolEnv("REVC_DISABLE_LOCAL_MISSIONS", gFeatureFlags.DisableLocalMissions);
	gFeatureFlags.DisableLocalSpawn =
	    ParseBoolEnv("REVC_DISABLE_LOCAL_SPAWN", gFeatureFlags.DisableLocalSpawn);
	gFeatureFlags.ServerAuthoritativeHUD =
	    ParseBoolEnv("REVC_SERVER_AUTHORITATIVE_HUD", gFeatureFlags.ServerAuthoritativeHUD);
	gFeatureFlags.ServerAuthoritativeWeather =
	    ParseBoolEnv("REVC_SERVER_AUTHORITATIVE_WEATHER", gFeatureFlags.ServerAuthoritativeWeather);
	gFeatureFlags.ServerAuthoritativeTime =
	    ParseBoolEnv("REVC_SERVER_AUTHORITATIVE_TIME", gFeatureFlags.ServerAuthoritativeTime);
	gFeatureFlags.DisableSPPopulationIfServerControlled =
	    ParseBoolEnv("REVC_DISABLE_SP_POPULATION_IF_SERVER_CONTROLLED", gFeatureFlags.DisableSPPopulationIfServerControlled);
#endif

	gFeatureFlags.EnableMPDebugOverlay =
	    ParseBoolEnv("REVC_ENABLE_MP_DEBUG_OVERLAY", gFeatureFlags.EnableMPDebugOverlay);
	gFeatureFlags.EnablePerformanceCounters =
	    ParseBoolEnv("REVC_ENABLE_PERF_COUNTERS", gFeatureFlags.EnablePerformanceCounters);
	gFeatureFlags.EnableRenderStateCache =
	    ParseBoolEnv("REVC_ENABLE_RENDER_STATE_CACHE", gFeatureFlags.EnableRenderStateCache);
	gFeatureFlags.EnableFrameAllocator =
	    ParseBoolEnv("REVC_ENABLE_FRAME_ALLOCATOR", gFeatureFlags.EnableFrameAllocator);
	gFeatureFlags.EnableEntityUpdateThrottling =
	    ParseBoolEnv("REVC_ENABLE_ENTITY_THROTTLING", gFeatureFlags.EnableEntityUpdateThrottling);
	gFeatureFlags.EnableNetworkRateLimits =
	    ParseBoolEnv("REVC_ENABLE_NETWORK_RATE_LIMITS", gFeatureFlags.EnableNetworkRateLimits);
	gFeatureFlags.EnableTextureCache =
	    ParseBoolEnv("REVC_ENABLE_TEXTURE_CACHE", gFeatureFlags.EnableTextureCache);
	gFeatureFlags.EnableDebugOverlay =
	    ParseBoolEnv("REVC_ENABLE_DEBUG_OVERLAY", gFeatureFlags.EnableDebugOverlay);
	gFeatureFlags.EnableSafeResourceValidation =
	    ParseBoolEnv("REVC_ENABLE_SAFE_RESOURCE_VALIDATION", gFeatureFlags.EnableSafeResourceValidation);
	gFeatureFlags.EnableDebugLogging =
	    ParseBoolEnv("REVC_ENABLE_DEBUG_LOGGING", gFeatureFlags.EnableDebugLogging);
	gFeatureFlags.EnableNetworkPacketLogging =
	    ParseBoolEnv("REVC_ENABLE_NETWORK_PACKET_LOGGING", gFeatureFlags.EnableNetworkPacketLogging);
	gFeatureFlags.EnableSynchronousLogFlush =
	    ParseBoolEnv("REVC_ENABLE_SYNC_LOG_FLUSH", gFeatureFlags.EnableSynchronousLogFlush);

	const char *csvPath = getenv("REVC_PERF_CSV_PATH");
	if(csvPath && csvPath[0] != '\0') {
		gFeatureFlags.EnablePerformanceCsvDump =
		    ParseBoolEnv("REVC_ENABLE_PERF_CSV", true);
		gFeatureFlags.PerformanceCsvPath = csvPath;
	} else {
		gFeatureFlags.EnablePerformanceCsvDump =
		    ParseBoolEnv("REVC_ENABLE_PERF_CSV", gFeatureFlags.EnablePerformanceCsvDump);
		if(gFeatureFlags.EnablePerformanceCsvDump && !gFeatureFlags.PerformanceCsvPath)
			gFeatureFlags.PerformanceCsvPath = "revc_perf.csv";
	}
	gFeatureFlags.PerformanceCsvIntervalFrames =
	    ParseUIntEnv("REVC_PERF_CSV_INTERVAL_FRAMES", gFeatureFlags.PerformanceCsvIntervalFrames);
}
