#pragma once

#include "common.h"

#include <stdint.h>

struct RenderStateCacheStats {
	uint32_t appliedStateChanges;
	uint32_t avoidedStateChanges;
	uint32_t appliedTextureBinds;
	uint32_t avoidedTextureBinds;
	uint32_t appliedSamplerChanges;
	uint32_t avoidedSamplerChanges;
};

class RenderStateCache {
public:
	void Reset(void);
	bool SetRenderState(uint32_t state, void *value);
	bool SetTexture(uint32_t stage, void *texture);
	bool SetSamplerState(uint32_t stage, uint32_t state, uint32_t value);
	void Invalidate(void);
	const RenderStateCacheStats &GetStats(void) const;
	void SetFallbackMode(bool enabled);

private:
	enum { MAX_RENDER_STATES = 256, MAX_TEXTURE_STAGES = 8, MAX_SAMPLER_STATES = 16 };

	bool m_valid = false;
	bool m_fallbackMode = false;
	uintptr_t m_renderStates[MAX_RENDER_STATES] {};
	bool m_renderStateValid[MAX_RENDER_STATES] {};
	void *m_textures[MAX_TEXTURE_STAGES] {};
	bool m_textureValid[MAX_TEXTURE_STAGES] {};
	uint32_t m_samplerStates[MAX_TEXTURE_STAGES][MAX_SAMPLER_STATES] {};
	bool m_samplerStateValid[MAX_TEXTURE_STAGES][MAX_SAMPLER_STATES] {};
	RenderStateCacheStats m_stats {};
};

extern RenderStateCache gRenderStateCache;

RwBool RwRenderStateSetCached(RwRenderState state, void *value);
