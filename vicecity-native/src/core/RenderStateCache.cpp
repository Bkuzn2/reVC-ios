#include "RenderStateCache.h"

#include "FeatureFlags.h"
#include "PerformanceCounters.h"

#include <string.h>

RenderStateCache gRenderStateCache;

void
RenderStateCache::Reset(void)
{
	m_valid = false;
	memset(m_renderStates, 0, sizeof(m_renderStates));
	memset(m_renderStateValid, 0, sizeof(m_renderStateValid));
	memset(m_textures, 0, sizeof(m_textures));
	memset(m_textureValid, 0, sizeof(m_textureValid));
	memset(m_samplerStates, 0, sizeof(m_samplerStates));
	memset(m_samplerStateValid, 0, sizeof(m_samplerStateValid));
	m_stats = RenderStateCacheStats {};
}

bool
RenderStateCache::SetRenderState(uint32_t state, void *value)
{
	if(m_fallbackMode || !gFeatureFlags.EnableRenderStateCache || state >= MAX_RENDER_STATES) {
		gPerformanceCounters.CountRenderStateChange();
		return RwRenderStateSet((RwRenderState)state, value) != FALSE;
	}

	const uintptr_t packedValue = (uintptr_t)value;
	if(m_valid && m_renderStateValid[state] && m_renderStates[state] == packedValue) {
		++m_stats.avoidedStateChanges;
		return true;
	}

	const RwBool result = RwRenderStateSet((RwRenderState)state, value);
	if(result != FALSE) {
		m_valid = true;
		m_renderStateValid[state] = true;
		m_renderStates[state] = packedValue;
		++m_stats.appliedStateChanges;
		gPerformanceCounters.CountRenderStateChange();
	}
	return result != FALSE;
}

bool
RenderStateCache::SetTexture(uint32_t stage, void *texture)
{
	if(stage >= MAX_TEXTURE_STAGES || stage != 0) {
		gPerformanceCounters.CountTextureBind();
		return RwRenderStateSet(rwRENDERSTATETEXTURERASTER, texture) != FALSE;
	}

	if(!m_fallbackMode && gFeatureFlags.EnableRenderStateCache && m_valid && m_textureValid[stage] &&
	   m_textures[stage] == texture) {
		++m_stats.avoidedTextureBinds;
		return true;
	}

	const RwBool result = RwRenderStateSet(rwRENDERSTATETEXTURERASTER, texture);
	if(result != FALSE) {
		m_valid = true;
		m_textureValid[stage] = true;
		m_textures[stage] = texture;
		++m_stats.appliedTextureBinds;
		gPerformanceCounters.CountTextureBind();
	}
	return result != FALSE;
}

bool
RenderStateCache::SetSamplerState(uint32_t stage, uint32_t state, uint32_t value)
{
	if(stage >= MAX_TEXTURE_STAGES || state >= MAX_SAMPLER_STATES) {
		++m_stats.appliedSamplerChanges;
		return true;
	}

	if(!m_fallbackMode && gFeatureFlags.EnableRenderStateCache && m_valid && m_samplerStateValid[stage][state] &&
	   m_samplerStates[stage][state] == value) {
		++m_stats.avoidedSamplerChanges;
		return true;
	}

	m_valid = true;
	m_samplerStateValid[stage][state] = true;
	m_samplerStates[stage][state] = value;
	++m_stats.appliedSamplerChanges;
	return true;
}

void
RenderStateCache::Invalidate(void)
{
	m_valid = false;
	memset(m_renderStateValid, 0, sizeof(m_renderStateValid));
	memset(m_textureValid, 0, sizeof(m_textureValid));
	memset(m_samplerStateValid, 0, sizeof(m_samplerStateValid));
}

const RenderStateCacheStats &
RenderStateCache::GetStats(void) const
{
	return m_stats;
}

void
RenderStateCache::SetFallbackMode(bool enabled)
{
	m_fallbackMode = enabled;
}

RwBool
RwRenderStateSetCached(RwRenderState state, void *value)
{
	return gRenderStateCache.SetRenderState((uint32_t)state, value) ? TRUE : FALSE;
}
