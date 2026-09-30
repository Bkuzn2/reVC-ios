#include "common.h"
#include "MobilePerfProfiler.h"

#ifdef MOBILE_PERF_PROFILER

#include <chrono>
#include <stdio.h>

#ifdef ANDROID
#include <android/log.h>
#endif

MobilePerfProfiler gMobilePerfProfiler;

static const char *const SectionNames[MOBILE_PERF_SECTION_COUNT] = {
	"Render",
	"PreRender",
	"Visibility",
	"Streaming",
	"World::Process",
	"Ped update",
	"Vehicle update",
	"Particles",
	"Shadows",
	"Coronas",
	"Water",
	"PostFX"
};

static const uint64_t REPORT_INTERVAL_US = 3000000;

uint64_t
MobilePerfProfiler::NowUs(void)
{
	return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(
	           std::chrono::steady_clock::now().time_since_epoch())
	    .count();
}

void
MobilePerfProfiler::BeginFrame(void)
{
	const uint64_t nowUs = NowUs();
	if(m_windowStartUs == 0)
		m_windowStartUs = nowUs;
	m_frameStartUs = nowUs;
}

void
MobilePerfProfiler::EndFrame(void)
{
	const uint64_t nowUs = NowUs();
	if(m_frameStartUs != 0) {
		const uint64_t frameUs = nowUs - m_frameStartUs;
		m_frameTotalUs += frameUs;
		if(frameUs > m_frameMaxUs)
			m_frameMaxUs = frameUs;
		++m_frames;
	}

	if(m_windowStartUs != 0 && nowUs - m_windowStartUs >= REPORT_INTERVAL_US)
		DumpAndReset(nowUs);
}

void
MobilePerfProfiler::AddSample(MobilePerfSection section, uint64_t elapsedUs)
{
	if(section < 0 || section >= MOBILE_PERF_SECTION_COUNT)
		return;

	SectionStats &stats = m_sections[section];
	stats.totalUs += elapsedUs;
	if(elapsedUs > stats.maxUs)
		stats.maxUs = elapsedUs;
	++stats.calls;
}

void
MobilePerfProfiler::DumpAndReset(uint64_t nowUs)
{
	const double windowMs = (double)(nowUs - m_windowStartUs) / 1000.0;
	const double fps = windowMs > 0.0 ? (double)m_frames * 1000.0 / windowMs : 0.0;
	const double avgFrameMs = m_frames != 0 ? (double)m_frameTotalUs / (double)m_frames / 1000.0 : 0.0;
	const double maxFrameMs = (double)m_frameMaxUs / 1000.0;
/*
#ifdef ANDROID
	__android_log_print(ANDROID_LOG_INFO, "MobilePerf",
	                    "FPS avg=%.1f frame_avg=%.3fms frame_max=%.3fms frames=%u window=%.0fms",
	                    fps, avgFrameMs, maxFrameMs, m_frames, windowMs);
#else
	printf("MobilePerf FPS avg=%.1f frame_avg=%.3fms frame_max=%.3fms frames=%u window=%.0fms\n",
	       fps, avgFrameMs, maxFrameMs, m_frames, windowMs);
#endif
*/
	for(int i = 0; i < MOBILE_PERF_SECTION_COUNT; ++i) {
		const SectionStats &stats = m_sections[i];
		if(stats.calls == 0)
			continue;

		const double totalMs = (double)stats.totalUs / 1000.0;
		const double avgMs = totalMs / (double)stats.calls;
		const double maxMs = (double)stats.maxUs / 1000.0;
		/*
#ifdef ANDROID
		__android_log_print(ANDROID_LOG_INFO, "MobilePerf",
		                    "%s avg=%.3fms max=%.3fms total=%.3fms calls=%u",
		                    SectionNames[i], avgMs, maxMs, totalMs, stats.calls);
#else
		printf("MobilePerf %s avg=%.3fms max=%.3fms total=%.3fms calls=%u\n",
		       SectionNames[i], avgMs, maxMs, totalMs, stats.calls);
#endif*/
	}

	for(int i = 0; i < MOBILE_PERF_SECTION_COUNT; ++i)
		m_sections[i] = SectionStats {};

	m_windowStartUs = nowUs;
	m_frameTotalUs = 0;
	m_frameMaxUs = 0;
	m_frames = 0;
}

MobilePerfScope::MobilePerfScope(MobilePerfSection section)
	: m_section(section), m_startUs(MobilePerfProfiler::NowUs())
{
}

MobilePerfScope::~MobilePerfScope(void)
{
	gMobilePerfProfiler.AddSample(m_section, MobilePerfProfiler::NowUs() - m_startUs);
}

#endif
