#pragma once

void ImGuiIntegration_Init(void);
void ImGuiIntegration_Shutdown(void);
void ImGuiIntegration_RenderFrame(void);
void ImGuiIntegration_BeginTiming(const char *name);
void ImGuiIntegration_EndTiming(const char *name);
void ImGuiIntegration_SetRenderStats(int drawCalls, int triangles, int modelsLoaded, int renderCalls);
void ImGuiIntegration_SetNetworkStats(float lossPercent, int channels, int ping);
void ImGuiIntegration_SetStreamingStats(float streamedMiB, float budgetMiB);
void ImGuiIntegration_SetTextureStats(float usedMiB, float budgetMiB);
void ImGuiIntegration_SetGlBufferStats(float indexMiB, float vertexMiB);
void ImGuiIntegration_SetDrawDebug(bool enabled);
