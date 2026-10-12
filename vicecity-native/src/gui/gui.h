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
void ImGuiIntegration_TouchReset(void);
void ImGuiIntegration_TouchImage(void *texture, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, unsigned int col);
void ImGuiIntegration_TouchCircle(float cx, float cy, float radius, unsigned int fill, unsigned int outline);
void ImGuiIntegration_TouchText(float cx, float cy, float pixelSize, const char *text, unsigned int col);
