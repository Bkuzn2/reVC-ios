#include "common.h"

#include <float.h>
#include <cstdlib>
#include <sys/resource.h>
#ifdef __ANDROID__
#include <sys/sysinfo.h>
#else
#include <sys/sysctl.h>
#include <mach/mach.h>
#endif
#include <cstdio>

#define IMGUI_INTEGRATION_IMPLEMENTATION
#include "imgui_integration.h"

#include "Clock.h"
#include "Frontend.h"
#include "Pad.h"
#include "Renderer.h"
#include "Streaming.h"
#include "Timer.h"
#include "main.h"
#include "rwcore.h"
#include "skeleton.h"
#include "skeleton/imgui/imgui.h"
#ifdef __ANDROID__
#include <android/log.h>
#endif
#include <Hud.h>

#define LOG_TAG "ImGuiFix"
#ifdef __ANDROID__
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#else
#define LOGD(...) printf(LOG_TAG ": " __VA_ARGS__)
#define LOGE(...) fprintf(stderr, LOG_TAG ": " __VA_ARGS__)
#endif

namespace {

    enum { IMGUI_MAX_TIMINGS = 16 };

    struct ImGuiTiming
    {
        const char *name;
        double startMs;
        float lastMs;
        float maxMs;
        bool active;
    };

    rw::Texture *gImGuiFontTexture;
    rw::RWDEVICE::Im2DVertex *gImGuiVertexBuffer;
    uint32 gImGuiIndexBufferSize;
    rw::uint16 *gImGuiIndexBuffer;
    int32 gImGuiVertexBufferSize;
    int32 gImGuiVertexBufferCapacity;
    bool gImGuiInitialized;
    bool gImGuiOverlayVisible = false;
    bool gImGuiMenuVisible = false;
    bool gImGuiStatsVisible = true;
    double gLastFrameMs;
    double gFpsWindowStartMs;
    int32 gFpsWindowFrames;
    float gMeasuredFps;
    float gFrameMs;
    double gSessionStartMs;
    ImGuiTiming gTimings[IMGUI_MAX_TIMINGS];
    ImFont* gCustomFont = nil;

    static const int32 kDebugVersionBuild = 1;
    static const bool kCollectDebugTimings = false;

    float gNetworkLossPercent;
    int32 gNetworkChannels;
    int32 gNetworkPing = -1;

    float gTextureUsedMiB;
    float gTextureBudgetMiB;

    struct DebugStatsCache
    {
        double updatedMs;
        int32 sessH;
        int32 sessM;
        int32 sessS;
        float rssMiB;
        float totalRamMiB;
        int32 modelsLoaded;
        int32 visibleEntities;
        int32 drawCalls;
        int32 triangleCount;
        float streamedMiB;
        float streamBudgetMiB;
        float glIndexMiB;
        float glVertexMiB;
    };

    DebugStatsCache gDebugStatsCache {};

    static float
    BytesToMiB(size_t bytes)
    {
        return (float)bytes / (1024.0f * 1024.0f);
    }

    static float
    GetProcessRssMiB(void)
    {
#ifdef __ANDROID__
        FILE *f = fopen("/proc/self/status", "r");
        if(f == nil)
            return 0.0f;

        char line[256];
        long rssKb = 0;
        while(fgets(line, sizeof(line), f)){
            if(strncmp(line, "VmRSS:", 6) == 0){
                sscanf(line + 6, "%ld", &rssKb);
                break;
            }
        }
        fclose(f);
        return (float)rssKb / 1024.0f;
#else
        struct task_basic_info info;
        mach_msg_type_number_t count = TASK_BASIC_INFO_COUNT;
        kern_return_t kr = task_info(mach_task_self(), TASK_BASIC_INFO,
                                     (task_info_t)&info, &count);
        if(kr != KERN_SUCCESS)
            return 0.0f;
        return BytesToMiB((size_t)info.resident_size);
#endif
    }

    static float
    GetTotalRamMiB(void)
    {
#ifdef __ANDROID__
        struct sysinfo info;
        if(sysinfo(&info) != 0)
            return 0.0f;
        return BytesToMiB((size_t)info.totalram * (size_t)info.mem_unit);
#else
        uint64_t memSize = 0;
        size_t len = sizeof(memSize);
        if(sysctlbyname("hw.memsize", &memSize, &len, nil, 0) != 0)
            return 0.0f;
        return BytesToMiB((size_t)memSize);
#endif
    }

    static int32
    CountLoadedModels(void)
    {
        static int32 sCachedCount;
        static double sLastScanMs;

        double now = RsTimer();
        if(sLastScanMs > 0.0 && now - sLastScanMs < 500.0)
            return sCachedCount;

        int32 count = 0;
        for(int32 i = 0; i < NUMSTREAMINFO; i++)
            if(CStreaming::ms_aInfoForModel[i].m_loadState == STREAMSTATE_LOADED)
                count++;

        sCachedCount = count;
        sLastScanMs = now;
        return count;
    }

    static ImGuiTiming*
    FindTiming(const char *name)
    {
        for(int32 i = 0; i < IMGUI_MAX_TIMINGS; i++)
            if(gTimings[i].name != nil && strcmp(gTimings[i].name, name) == 0)
                return &gTimings[i];
        for(int32 i = 0; i < IMGUI_MAX_TIMINGS; i++){
            if(gTimings[i].name == nil){
                gTimings[i].name = name;
                return &gTimings[i];
            }
        }
        return nil;
    }

    static bool
    IsDebugUiVisible(void)
    {
        return gImGuiOverlayVisible || gImGuiMenuVisible;
    }

    static void
    DestroyDeviceObjects(void)
    {
        if(gImGuiFontTexture != nil){
            gImGuiFontTexture->destroy();
            gImGuiFontTexture = nil;
        }
        if(gImGuiVertexBuffer != nil){
            rwFree(gImGuiVertexBuffer);
            gImGuiVertexBuffer = nil;
        }
        gImGuiVertexBufferSize = 0;
        gImGuiVertexBufferCapacity = 0;
        if(gImGuiIndexBuffer != nil){
            rwFree(gImGuiIndexBuffer);
            gImGuiIndexBuffer = nil;
        }
        gImGuiIndexBufferSize = 0;
    }

    static bool
    CreateFontsTexture(void)
    {
        ImGuiIO &io = ImGui::GetIO();
        unsigned char *pixels = nil;
        int width = 0;
        int height = 0;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height, nil);

        rw::Image *image = rw::Image::create(width, height, 32);
        if(image == nil)
            return false;
        image->allocate();
        memcpy(image->pixels, pixels, width * height * 4);

        gImGuiFontTexture = rw::Texture::create(rw::Raster::createFromImage(image));
        image->destroy();

        if(gImGuiFontTexture == nil)
            return false;

        gImGuiFontTexture->setFilter(rw::Texture::LINEAR);
        io.Fonts->TexID = gImGuiFontTexture;
        return true;
    }

    static ImFont*
    LoadArialFont(void)
    {
        ImGuiIO& io = ImGui::GetIO();
        const char* fontPaths[] = {
                "/Users/user/reVC/samp/fonts/arial.ttf"
        };

        for(int32 i = 0; i < ARRAY_SIZE(fontPaths); ++i) {
            FILE* testFile = fopen(fontPaths[i], "rb");
            if (!testFile)
                continue;
            fclose(testFile);

            ImFont* font = io.Fonts->AddFontFromFileTTF(fontPaths[i], 22.0f, nil, io.Fonts->GetGlyphRangesCyrillic());
            if(font != nil)
                return font;
        }

        return nil;
    }

    static bool
    BeginFrame(void)
    {
        if(gImGuiFontTexture == nil && !CreateFontsTexture())
            return false;

        ImGuiIO &io = ImGui::GetIO();
        io.DisplaySize = ImVec2(SCREEN_WIDTH, SCREEN_HEIGHT);

        float deltaSeconds = CTimer::GetTimeStepInMilliseconds() / 1000.0f;
        if(deltaSeconds <= 0.0f)
            deltaSeconds = 1.0f / 60.0f;
        io.DeltaTime = deltaSeconds;

        double now = RsTimer();
        if(gLastFrameMs > 0.0){
            gFrameMs = (float)(now - gLastFrameMs);
            if(gFpsWindowStartMs <= 0.0)
                gFpsWindowStartMs = gLastFrameMs;
            ++gFpsWindowFrames;
            double fpsWindowMs = now - gFpsWindowStartMs;
            if(fpsWindowMs >= 500.0) {
                gMeasuredFps = (float)((double)gFpsWindowFrames * 1000.0 / fpsWindowMs);
                gFpsWindowStartMs = now;
                gFpsWindowFrames = 0;
            }
        }
        gLastFrameMs = now;

        ImGui::NewFrame();
        return true;
    }

    static void
    RenderDrawData(ImDrawData *drawData)
    {
        if(drawData == nil || drawData->TotalVtxCount <= 0)
            return;

        int totalVtxCount = drawData->TotalVtxCount;
        int totalIdxCount = drawData->TotalIdxCount;

        if(gImGuiVertexBuffer == nil || gImGuiVertexBufferCapacity < totalVtxCount){
            if(gImGuiVertexBuffer != nil)
                rwFree(gImGuiVertexBuffer);
            gImGuiVertexBufferCapacity = totalVtxCount + 2000;
            gImGuiVertexBuffer = rwNewT(rw::RWDEVICE::Im2DVertex, gImGuiVertexBufferCapacity, 0);
        }

        if(gImGuiIndexBuffer == nil || gImGuiIndexBufferSize < totalIdxCount){
            if(gImGuiIndexBuffer != nil)
                rwFree(gImGuiIndexBuffer);
            gImGuiIndexBufferSize = totalIdxCount + 6000;
            gImGuiIndexBuffer = (rw::uint16*)rwMalloc(gImGuiIndexBufferSize * sizeof(rw::uint16), 0);
        }

        float xoff = 0.0f;
        float yoff = 0.0f;
#ifdef RWHALFPIXEL
        xoff = -0.5f;
    yoff = 0.5f;
#endif

        rw::Camera *camera = (rw::Camera*)RwCameraGetCurrentCamera();
        if(camera == nil)
            return;

        rw::RWDEVICE::Im2DVertex *vertexDst = gImGuiVertexBuffer;
        rw::uint16 *indexDst = gImGuiIndexBuffer;
        float recipZ = 1.0f / camera->nearPlane;

        for(int32 listIndex = 0; listIndex < drawData->CmdListsCount; listIndex++){
            const ImDrawList *cmdList = drawData->CmdLists[listIndex];
            const ImDrawVert *vertexSrc = cmdList->VtxBuffer.Data;
            int vtxCount = cmdList->VtxBuffer.Size;

            for(int32 vertexIndex = 0; vertexIndex < vtxCount; vertexIndex++){
                vertexDst[vertexIndex].setScreenX(vertexSrc[vertexIndex].pos.x + xoff);
                vertexDst[vertexIndex].setScreenY(vertexSrc[vertexIndex].pos.y + yoff);
                vertexDst[vertexIndex].setScreenZ(rw::im2d::GetNearZ());
                vertexDst[vertexIndex].setCameraZ(camera->nearPlane);
                vertexDst[vertexIndex].setRecipCameraZ(recipZ);
                vertexDst[vertexIndex].setColor(vertexSrc[vertexIndex].col & 0xFF,
                                                vertexSrc[vertexIndex].col >> 8 & 0xFF,
                                                vertexSrc[vertexIndex].col >> 16 & 0xFF,
                                                vertexSrc[vertexIndex].col >> 24 & 0xFF);
                vertexDst[vertexIndex].setU(vertexSrc[vertexIndex].uv.x, recipZ);
                vertexDst[vertexIndex].setV(vertexSrc[vertexIndex].uv.y, recipZ);
            }

            memcpy(indexDst, cmdList->IdxBuffer.Data, cmdList->IdxBuffer.Size * sizeof(rw::uint16));

            vertexDst += vtxCount;
            indexDst += cmdList->IdxBuffer.Size;
        }

        int32 vertexAlpha = rw::GetRenderState(rw::VERTEXALPHA);
        int32 srcBlend = rw::GetRenderState(rw::SRCBLEND);
        int32 dstBlend = rw::GetRenderState(rw::DESTBLEND);
        int32 zTest = rw::GetRenderState(rw::ZTESTENABLE);
        int32 cullMode = rw::GetRenderState(rw::CULLMODE);
        void *textureRaster = rw::GetRenderStatePtr(rw::TEXTURERASTER);
        int32 addressU = rw::GetRenderState(rw::TEXTUREADDRESSU);
        int32 addressV = rw::GetRenderState(rw::TEXTUREADDRESSV);
        int32 filter = rw::GetRenderState(rw::TEXTUREFILTER);

        rw::SetRenderState(rw::VERTEXALPHA, 1);
        rw::SetRenderState(rw::SRCBLEND, rw::BLENDSRCALPHA);
        rw::SetRenderState(rw::DESTBLEND, rw::BLENDINVSRCALPHA);
        rw::SetRenderState(rw::ZTESTENABLE, 0);
        rw::SetRenderState(rw::CULLMODE, rw::CULLNONE);

        int32 vertexOffset = 0;
        int32 indexOffset = 0;

        for(int32 listIndex = 0; listIndex < drawData->CmdListsCount; listIndex++){
            const ImDrawList *cmdList = drawData->CmdLists[listIndex];

            for(int32 cmdIndex = 0; cmdIndex < cmdList->CmdBuffer.Size; cmdIndex++){
                const ImDrawCmd *drawCmd = &cmdList->CmdBuffer[cmdIndex];
                if(drawCmd->UserCallback != nil){
                    drawCmd->UserCallback(cmdList, drawCmd);
                }else{
                    rw::Texture *texture = (rw::Texture*)drawCmd->TextureId;
                    if(texture != nil && texture->raster != nil){
                        rw::SetRenderStatePtr(rw::TEXTURERASTER, texture->raster);
                        rw::SetRenderState(rw::TEXTUREADDRESSU, texture->getAddressU());
                        rw::SetRenderState(rw::TEXTUREADDRESSV, texture->getAddressV());
                        rw::SetRenderState(rw::TEXTUREFILTER, texture->getFilter());
                    }else{
                        rw::SetRenderStatePtr(rw::TEXTURERASTER, nil);
                    }

                    rw::im2d::RenderIndexedPrimitive(rw::PRIMTYPETRILIST,
                                                     gImGuiVertexBuffer + vertexOffset,
                                                     cmdList->VtxBuffer.Size,
                                                     gImGuiIndexBuffer + indexOffset,
                                                     drawCmd->ElemCount);
                }
                indexOffset += drawCmd->ElemCount;
            }
            vertexOffset += cmdList->VtxBuffer.Size;
        }

        rw::SetRenderState(rw::VERTEXALPHA, vertexAlpha);
        rw::SetRenderState(rw::SRCBLEND, srcBlend);
        rw::SetRenderState(rw::DESTBLEND, dstBlend);
        rw::SetRenderState(rw::ZTESTENABLE, zTest);
        rw::SetRenderState(rw::CULLMODE, cullMode);
        rw::SetRenderStatePtr(rw::TEXTURERASTER, textureRaster);
        rw::SetRenderState(rw::TEXTUREADDRESSU, addressU);
        rw::SetRenderState(rw::TEXTUREADDRESSV, addressV);
        rw::SetRenderState(rw::TEXTUREFILTER, filter);
    }

    static void
    DrawDebugStatsOverlay(void)
    {
        ImGuiWindowFlags flags =
                ImGuiWindowFlags_NoDecoration |
                ImGuiWindowFlags_AlwaysAutoResize |
                ImGuiWindowFlags_NoSavedSettings |
                ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_NoFocusOnAppearing |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoInputs;

        float posY = SCREEN_HEIGHT * 0.65f;
        if(posY < 24.0f)
            posY = 24.0f;

        ImGui::SetNextWindowPos(ImVec2(3.0f, posY), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.0f);

        if(!ImGui::Begin("ReVC Debug Stats##overlay", nil, flags)){
            ImGui::End();
            return;
        }

        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::SetWindowFontScale(0.55f);

        double nowMs = RsTimer();
        if(gDebugStatsCache.updatedMs <= 0.0 || nowMs - gDebugStatsCache.updatedMs >= 500.0) {
            double sessionMs = nowMs - gSessionStartMs;
            if(sessionMs < 0.0)
                sessionMs = 0.0;
            int32 sessionSec = (int32)(sessionMs / 1000.0);
            gDebugStatsCache.sessH = sessionSec / 3600;
            gDebugStatsCache.sessM = (sessionSec % 3600) / 60;
            gDebugStatsCache.sessS = sessionSec % 60;
            gDebugStatsCache.rssMiB = GetProcessRssMiB();
            gDebugStatsCache.totalRamMiB = GetTotalRamMiB();
            gDebugStatsCache.modelsLoaded = CountLoadedModels();
            gDebugStatsCache.visibleEntities = CRenderer::GetNoOfVisibleEntities();
            gDebugStatsCache.drawCalls = CRenderer::GetFrameDrawCalls();
            gDebugStatsCache.triangleCount = CRenderer::GetFrameTriangleCount();
            gDebugStatsCache.streamedMiB = BytesToMiB(CStreaming::ms_memoryUsed);
            gDebugStatsCache.streamBudgetMiB = BytesToMiB(CStreaming::ms_memoryAvailable);
            gDebugStatsCache.glIndexMiB = BytesToMiB((size_t)gImGuiIndexBufferSize * sizeof(rw::uint16));
            gDebugStatsCache.glVertexMiB =
                    BytesToMiB((size_t)gImGuiVertexBufferCapacity * sizeof(rw::RWDEVICE::Im2DVertex));
            gDebugStatsCache.updatedMs = nowMs;
        }
        const int32 bits = (int32)(sizeof(void*) * 8);

        ImGui::Text("FPS: %5.1f | Network: %4.1f%%, %d, %d",
                   gMeasuredFps,
                    gNetworkLossPercent, gNetworkChannels, gNetworkPing);

        ImGui::Text("Calls: %d | Tris: %d | Models: %d | Render: %d",
                    gDebugStatsCache.drawCalls, gDebugStatsCache.triangleCount,
                    gDebugStatsCache.modelsLoaded, gDebugStatsCache.visibleEntities);

        ImGui::Text("Stream: %5.1f/%.1f MB | RAM: %6.1f/%.1f MB",
                    gDebugStatsCache.streamedMiB, gDebugStatsCache.streamBudgetMiB,
                    gDebugStatsCache.rssMiB, gDebugStatsCache.totalRamMiB);

        ImGui::Text("Tex: %5.1f/%.1f MB | Session: %02d:%02d:%02d | ios %d [%d]",
                    gTextureUsedMiB, gTextureBudgetMiB, gDebugStatsCache.sessH,
                    gDebugStatsCache.sessM, gDebugStatsCache.sessS,
                    kDebugVersionBuild, bits);

        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::End();
    }

#if SAMP_DEBUG_FORCE_MAP_VISIBILITY
    static constexpr bool kDrawSaMapDebugOverlay = false;

    static void
    DrawSaMapDebugOverlay(void)
    {
        if(!kDrawSaMapDebugOverlay)
            return;

        const char *lines[16];
        const int32 numLines = CStreaming::GetSaMapDebugOverlayLines(lines, 16);

        ImGuiWindowFlags flags =
                ImGuiWindowFlags_NoDecoration |
                ImGuiWindowFlags_AlwaysAutoResize |
                ImGuiWindowFlags_NoSavedSettings |
                ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_NoFocusOnAppearing |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoInputs;

        ImGui::SetNextWindowPos(ImVec2(16.0f, 78.0f), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.28f);

        if(!ImGui::Begin("SA Map Debug##overlay", nil, flags)){
            ImGui::End();
            return;
        }

        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::SetWindowFontScale(0.82f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.95f, 0.25f, 1.0f));
        for(int32 i = 0; i < numLines; i++)
            ImGui::TextUnformatted(lines[i]);
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::End();
    }
#endif

    static void
    DrawDebugMenu(void)
    {
        ImGui::SetNextWindowPos(ImVec2(SCREEN_WIDTH - 400.0f, 72.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(380, 200), ImGuiCond_FirstUseEver);

        if(!ImGui::Begin("Debug Menu", &gImGuiMenuVisible, ImGuiWindowFlags_NoSavedSettings)){
            ImGui::End();
            return;
        }

        if (ImGui::Button("X", ImVec2(44.0f, 44.0f))) {
            gImGuiMenuVisible = false;
        }

        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "Debug Menu");
        ImGui::Spacing();
        ImGui::Text("Empty menu - add your content here");

        ImGui::End();
    }

    static void
    DrawDebugButton(void)
    {
        bool isTablet = (SCREEN_WIDTH >= 1024) || ((float)SCREEN_HEIGHT / (float)SCREEN_WIDTH) < 1.6f;
        float posY = isTablet ? 618.0f : 18.0f;

        ImGui::SetNextWindowPos(ImVec2(SCREEN_WIDTH - 120.0f, posY), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.45f);

        if(!ImGui::Begin("##DebugMenuButton", nil,
                         ImGuiWindowFlags_NoDecoration |
                         ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoMove)){
            ImGui::End();
            return;
        }

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.5f, 0.8f, 0.9f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.3f, 0.6f, 0.9f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.1f, 0.3f, 0.6f, 1.0f));

        if(ImGui::Button("D", ImVec2(80.0f, 80.0f))) {
            gImGuiMenuVisible = true;
        }

        ImGui::PopStyleColor(3);
        ImGui::End();
    }

    static float
    CalcUiScale(void)
    {
        float scale = SCREEN_HEIGHT / 720.0f;
        return Clamp(scale, 1.0f, 1.85f);
    }

    static void
    ApplyStyle(float scale)
    {
        ImGui::StyleColorsDark();
        ImGuiStyle &style = ImGui::GetStyle();
        style.ScaleAllSizes(1.10f * scale);
        style.WindowRounding = 8.0f;
        style.FrameRounding = 6.0f;
        style.GrabRounding = 6.0f;
        style.ScrollbarSize = 26.0f;
        style.WindowBorderSize = 0.0f;
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.09f, 0.12f, 0.82f);
        style.Colors[ImGuiCol_Border] = ImVec4(0.18f, 0.64f, 0.74f, 0.30f);
        style.Colors[ImGuiCol_Text] = ImVec4(0.96f, 0.98f, 0.99f, 1.0f);
        style.Colors[ImGuiCol_Separator] = ImVec4(0.18f, 0.64f, 0.74f, 0.45f);
    }

} // namespace

void
ImGuiIntegration_Init(void)
{
    if(gImGuiInitialized)
        return;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nil;
    io.LogFilename = nil;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;

    gCustomFont = LoadArialFont();

    if (gCustomFont != nil) {
        io.FontDefault = gCustomFont;
    } else {
        io.Fonts->AddFontDefault();
    }

    io.FontGlobalScale = CalcUiScale();

    ApplyStyle(CalcUiScale());
    gSessionStartMs = RsTimer();
    gImGuiInitialized = true;

    gImGuiOverlayVisible = true;
    gImGuiStatsVisible = true;
}

void
ImGuiIntegration_Shutdown(void)
{
    if(!gImGuiInitialized)
        return;

    DestroyDeviceObjects();
    ImGui::DestroyContext();
    gImGuiInitialized = false;
}

void
ImGuiIntegration_RenderFrame(void)
{
    if(!gImGuiInitialized)
        return;

    if(CPad::GetPad(0)->GetFJustDown(10))
        gImGuiOverlayVisible = !gImGuiOverlayVisible;

    if(!BeginFrame())
        return;

    if(gImGuiOverlayVisible && gImGuiStatsVisible)
        DrawDebugStatsOverlay();

    ImGui::Render();
    RenderDrawData(ImGui::GetDrawData());
}

void
ImGuiIntegration_BeginTiming(const char *name)
{
    if(!kCollectDebugTimings || !IsDebugUiVisible())
        return;

    ImGuiTiming *timing = FindTiming(name);
    if(timing == nil)
        return;
    timing->startMs = RsTimer();
    timing->active = true;
}

void
ImGuiIntegration_EndTiming(const char *name)
{
    if(!kCollectDebugTimings || !IsDebugUiVisible())
        return;

    ImGuiTiming *timing = FindTiming(name);
    if(timing == nil || !timing->active)
        return;
    timing->lastMs = (float)(RsTimer() - timing->startMs);
    timing->maxMs = Max(timing->maxMs, timing->lastMs);
    timing->active = false;
}

void
ImGuiIntegration_SetNetworkStats(float lossPercent, int channels, int ping)
{
    gNetworkLossPercent = lossPercent;
    gNetworkChannels = channels;
    gNetworkPing = ping;
}

void
ImGuiIntegration_SetTextureStats(float usedMiB, float budgetMiB)
{
    gTextureUsedMiB = usedMiB;
    gTextureBudgetMiB = budgetMiB;
}
