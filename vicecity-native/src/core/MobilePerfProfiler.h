#pragma once

#include <stdint.h>

#ifdef MOBILE_PERF_PROFILER

enum MobilePerfSection
{
	MOBILE_PERF_RENDER = 0,
	MOBILE_PERF_PRERENDER,
	MOBILE_PERF_VISIBILITY,
	MOBILE_PERF_STREAMING,
	MOBILE_PERF_WORLD_PROCESS,
	MOBILE_PERF_PED_UPDATE,
	MOBILE_PERF_VEHICLE_UPDATE,
	MOBILE_PERF_PARTICLES,
	MOBILE_PERF_SHADOWS,
	MOBILE_PERF_CORONAS,
	MOBILE_PERF_WATER,
	MOBILE_PERF_POSTFX,
	MOBILE_PERF_SECTION_COUNT
};

class MobilePerfProfiler
{
public:
	void BeginFrame(void);
	void EndFrame(void);
	void AddSample(MobilePerfSection section, uint64_t elapsedUs);

	static uint64_t NowUs(void);

private:
	struct SectionStats
	{
		uint64_t totalUs;
		uint64_t maxUs;
		uint32_t calls;
	};

	void DumpAndReset(uint64_t nowUs);

	SectionStats m_sections[MOBILE_PERF_SECTION_COUNT] {};
	uint64_t m_frameStartUs {};
	uint64_t m_windowStartUs {};
	uint64_t m_frameTotalUs {};
	uint64_t m_frameMaxUs {};
	uint32_t m_frames {};
};

class MobilePerfScope
{
public:
	explicit MobilePerfScope(MobilePerfSection section);
	~MobilePerfScope(void);

private:
	MobilePerfSection m_section;
	uint64_t m_startUs;
};

extern MobilePerfProfiler gMobilePerfProfiler;

#define MOBILE_PERF_JOIN_INNER(a, b) a##b
#define MOBILE_PERF_JOIN(a, b) MOBILE_PERF_JOIN_INNER(a, b)
#define MOBILE_PERF_SCOPED(section) MobilePerfScope MOBILE_PERF_JOIN(mobilePerfScope, __LINE__)(section)
#define MOBILE_PERF_BEGIN_FRAME() gMobilePerfProfiler.BeginFrame()
#define MOBILE_PERF_END_FRAME() gMobilePerfProfiler.EndFrame()

#else

#define MOBILE_PERF_SCOPED(section) ((void)0)
#define MOBILE_PERF_BEGIN_FRAME() ((void)0)
#define MOBILE_PERF_END_FRAME() ((void)0)

#endif
