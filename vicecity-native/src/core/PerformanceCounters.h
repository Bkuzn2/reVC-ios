#pragma once

#include <stddef.h>
#include <stdint.h>

struct PerformanceFrameStats {
	uint64_t frameIndex;
	double frameTimeMs;
	uint32_t drawCalls;
	uint32_t renderStateChanges;
	uint32_t textureBinds;
	uint32_t visibleEntities;
	uint32_t updatedEntities;
	uint32_t vehicleUpdates;
	uint32_t pedUpdates;
	uint32_t objectUpdates;
	uint32_t allocationsPerFrame;
	uint32_t packetsIn;
	uint32_t packetsOut;
	uint64_t bytesIn;
	uint64_t bytesOut;
};

class PerformanceCounters {
public:
	void BeginFrame(void);
	void EndFrame(void);
	void CountDrawCall(void);
	void CountRenderStateChange(void);
	void CountTextureBind(void);
	void CountVisibleEntity(void);
	void CountEntityUpdate(void);
	void CountVehicleUpdate(void);
	void CountPedUpdate(void);
	void CountObjectUpdate(void);
	void CountAllocation(void);
	void CountPacketIn(size_t bytes);
	void CountPacketOut(size_t bytes);
	void DumpToConsole(void) const;
	void DumpToCSV(const char *path) const;
	const PerformanceFrameStats &GetStats(void) const;

private:
	PerformanceFrameStats m_stats {};
	uint64_t m_frameStartTicks {};
};

extern PerformanceCounters gPerformanceCounters;
