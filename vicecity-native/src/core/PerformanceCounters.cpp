#include "PerformanceCounters.h"

#include "FeatureFlags.h"

#include <chrono>
#include <stdio.h>

PerformanceCounters gPerformanceCounters;

static uint64_t
NowTicks(void)
{
	return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
	           std::chrono::steady_clock::now().time_since_epoch())
	    .count();
}

void
PerformanceCounters::BeginFrame(void)
{
	if(!gFeatureFlags.EnablePerformanceCounters)
		return;

	const uint64_t nextFrame = m_stats.frameIndex + 1;
	m_stats = PerformanceFrameStats {};
	m_stats.frameIndex = nextFrame;
	m_frameStartTicks = NowTicks();
}

void
PerformanceCounters::EndFrame(void)
{
	if(!gFeatureFlags.EnablePerformanceCounters)
		return;

	const uint64_t now = NowTicks();
	if(m_frameStartTicks != 0)
		m_stats.frameTimeMs = (double)(now - m_frameStartTicks) / 1000.0;

	if(gFeatureFlags.EnablePerformanceCsvDump && gFeatureFlags.PerformanceCsvPath &&
	   gFeatureFlags.PerformanceCsvPath[0] != '\0' && gFeatureFlags.PerformanceCsvIntervalFrames != 0 &&
	   (m_stats.frameIndex % gFeatureFlags.PerformanceCsvIntervalFrames) == 0)
		DumpToCSV(gFeatureFlags.PerformanceCsvPath);
}

void PerformanceCounters::CountDrawCall(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.drawCalls; }
void PerformanceCounters::CountRenderStateChange(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.renderStateChanges; }
void PerformanceCounters::CountTextureBind(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.textureBinds; }
void PerformanceCounters::CountVisibleEntity(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.visibleEntities; }
void PerformanceCounters::CountEntityUpdate(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.updatedEntities; }
void PerformanceCounters::CountVehicleUpdate(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.vehicleUpdates; }
void PerformanceCounters::CountPedUpdate(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.pedUpdates; }
void PerformanceCounters::CountObjectUpdate(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.objectUpdates; }
void PerformanceCounters::CountAllocation(void) { if(gFeatureFlags.EnablePerformanceCounters) ++m_stats.allocationsPerFrame; }

void
PerformanceCounters::CountPacketIn(size_t bytes)
{
	if(!gFeatureFlags.EnablePerformanceCounters)
		return;
	++m_stats.packetsIn;
	m_stats.bytesIn += (uint64_t)bytes;
}

void
PerformanceCounters::CountPacketOut(size_t bytes)
{
	if(!gFeatureFlags.EnablePerformanceCounters)
		return;
	++m_stats.packetsOut;
	m_stats.bytesOut += (uint64_t)bytes;
}

void
PerformanceCounters::DumpToConsole(void) const
{
	printf("perf frame=%llu frame_ms=%.3f draw=%u state=%u tex=%u visible=%u updated=%u alloc=%u packets=%u/%u bytes=%llu/%llu\n",
	       (unsigned long long)m_stats.frameIndex, m_stats.frameTimeMs, m_stats.drawCalls,
	       m_stats.renderStateChanges, m_stats.textureBinds, m_stats.visibleEntities,
	       m_stats.updatedEntities, m_stats.allocationsPerFrame, m_stats.packetsIn,
	       m_stats.packetsOut, (unsigned long long)m_stats.bytesIn, (unsigned long long)m_stats.bytesOut);
}

void
PerformanceCounters::DumpToCSV(const char *path) const
{
	if(!path || path[0] == '\0')
		return;

	FILE *file = fopen(path, "ab");
	if(!file)
		return;

	if(ftell(file) == 0)
		fprintf(file, "frame,frame_ms,draw_calls,state_changes,texture_binds,visible_entities,updated_entities,allocations,packets_in,packets_out,bytes_in,bytes_out\n");

	fprintf(file, "%llu,%.3f,%u,%u,%u,%u,%u,%u,%u,%u,%llu,%llu\n",
	        (unsigned long long)m_stats.frameIndex, m_stats.frameTimeMs, m_stats.drawCalls,
	        m_stats.renderStateChanges, m_stats.textureBinds, m_stats.visibleEntities,
	        m_stats.updatedEntities, m_stats.allocationsPerFrame, m_stats.packetsIn,
	        m_stats.packetsOut, (unsigned long long)m_stats.bytesIn, (unsigned long long)m_stats.bytesOut);
	fclose(file);
}

const PerformanceFrameStats &
PerformanceCounters::GetStats(void) const
{
	return m_stats;
}
