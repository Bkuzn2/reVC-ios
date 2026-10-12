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
#include "gui.h"

#include "Clock.h"
#include "Camera.h"
#include "Frontend.h"
#include "Pad.h"
#include "PlayerInfo.h"
#include "Renderer.h"
#include "Streaming.h"
#include "Timer.h"
#include "TxdStore.h"
#include "World.h"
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
    RwIm2DVertex *gImGuiVertexBuffer;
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

    static const int32 kDebugVersionBuild = 1;
    static const char kNativeBuildText[] = "Native Build: " __DATE__ " " __TIME__;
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
        uint64_t drawCalls;
        uint64_t triangleCount;
        float streamedMiB;
        float streamBudgetMiB;
        float glIndexMiB;
        float glVertexMiB;
    };

    DebugStatsCache gDebugStatsCache {};

    struct TextureMemoryEstimate
    {
        size_t bytes;
    };

    static RwTexture*
    CountTextureMemory(RwTexture *texture, void *data)
    {
        TextureMemoryEstimate *estimate = (TextureMemoryEstimate*)data;
        if(texture == nil || texture->raster == nil)
            return texture;

        const RwRaster *raster = texture->raster;
        if(raster->width > 0 && raster->height > 0 && raster->depth > 0)
            estimate->bytes += (size_t)raster->width * (size_t)raster->height *
                               (size_t)raster->depth / 8;
        return texture;
    }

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

    static ImFont*
    LoadImGuiFont(void)
    {
        ImGuiIO &io = ImGui::GetIO();
        const char *fontPaths[] = {
            "/Users/user/reVC/samp/fonts/arial_bold.ttf"
        };

        for(int32 i = 0; i < ARRAY_SIZE(fontPaths); i++){
            FILE *fontFile = fopen(fontPaths[i], "rb");
            if(fontFile == nil){
                LOGE("Cannot open font file: %s", fontPaths[i]);
                continue;
            }
            fclose(fontFile);

            ImFont *font = io.Fonts->AddFontFromFileTTF(
                    fontPaths[i], 26.0f, nil, io.Fonts->GetGlyphRangesCyrillic());
            if(font != nil){
                LOGD("Loaded font: %s", fontPaths[i]);
                return font;
            }

            LOGE("Failed to parse font file: %s", fontPaths[i]);
        }
        LOGE("No external font could be loaded; using embedded ImGui font");
        ImFontConfig fontConfig;
        fontConfig.SizePixels = 26.0f;
        fontConfig.GlyphRanges = io.Fonts->GetGlyphRangesCyrillic();
        return io.Fonts->AddFontDefault(&fontConfig);
    }

    static bool
    IsDebugUiVisible(void)
    {
        return gImGuiOverlayVisible || gImGuiMenuVisible;
    }

    // ---- Touch widget command queue (filled by CTouch::Draw, drained in RenderFrame) ----
    enum TouchCmdType { TOUCHCMD_IMAGE, TOUCHCMD_CIRCLE, TOUCHCMD_TEXT };
    enum { TOUCH_MAX_CMDS = 256 };

    struct TouchCmd
    {
        int32 type;
        void *texture;
        float p[8];
        float size;
        unsigned int col;
        unsigned int col2;
        char text[16];
    };

    TouchCmd gTouchCmds[TOUCH_MAX_CMDS];
    int32 gTouchCmdCount;

    static TouchCmd*
    PushTouchCmd(int32 type)
    {
        if(!gImGuiInitialized || gTouchCmdCount >= TOUCH_MAX_CMDS)
            return nil;
        TouchCmd *cmd = &gTouchCmds[gTouchCmdCount++];
        memset(cmd, 0, sizeof(*cmd));
        cmd->type = type;
        return cmd;
    }

    static void
    DrawTouchWidgets(void)
    {
        ImDrawList *dl = ImGui::GetBackgroundDrawList();
        ImFont *font = ImGui::GetFont();

        for(int32 i = 0; i < gTouchCmdCount; i++){
            const TouchCmd &c = gTouchCmds[i];
            switch(c.type){
                case TOUCHCMD_IMAGE:
                    if(c.texture == nil)
                        break;
                    dl->AddImageQuad((ImTextureID)c.texture,
                                     ImVec2(c.p[0], c.p[1]), ImVec2(c.p[2], c.p[3]),
                                     ImVec2(c.p[4], c.p[5]), ImVec2(c.p[6], c.p[7]),
                                     ImVec2(0.0f, 0.0f), ImVec2(1.0f, 0.0f),
                                     ImVec2(1.0f, 1.0f), ImVec2(0.0f, 1.0f), c.col);
                    break;
                case TOUCHCMD_CIRCLE: {
                    // outer ring = outline colour, inner disc = fill colour (same look as the old polygon ring)
                    const float r = c.p[2];
                    dl->AddCircleFilled(ImVec2(c.p[0], c.p[1]), r, c.col2, 32);
                    dl->AddCircleFilled(ImVec2(c.p[0], c.p[1]), r * 0.82f, c.col, 32);
                    break;
                }
                case TOUCHCMD_TEXT: {
                    // centred on (p0, p1), with a 1px drop shadow
                    ImVec2 ts = font->CalcTextSizeA(c.size, FLT_MAX, 0.0f, c.text);
                    ImVec2 pos(c.p[0] - ts.x * 0.5f, c.p[1] - ts.y * 0.5f);
                    dl->AddText(font, c.size, ImVec2(pos.x + 1.0f, pos.y + 1.0f),
                                c.col & 0xFF000000u, c.text);
                    dl->AddText(font, c.size, pos, c.col, c.text);
                    break;
                }
            }
        }
        gTouchCmdCount = 0;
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
            gImGuiVertexBuffer = rwNewT(RwIm2DVertex, gImGuiVertexBufferCapacity, 0);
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

        RwIm2DVertex *vertexDst = gImGuiVertexBuffer;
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
    DrawStatsOverlay(void)
    {
        ImGuiWindowFlags flags =
                ImGuiWindowFlags_NoDecoration |
                ImGuiWindowFlags_AlwaysAutoResize |
                ImGuiWindowFlags_NoSavedSettings |
                ImGuiWindowFlags_NoNav |
                ImGuiWindowFlags_NoFocusOnAppearing |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoInputs;

        ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.0f);

        if(!ImGui::Begin("ReVC Runtime Stats##overlay", nil, flags)){
            ImGui::End();
            return;
        }

        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

        ImGui::SetWindowFontScale(1.50f);
        ImGui::Text("FPS: %.1f", gMeasuredFps);
        ImGui::SetWindowFontScale(1.50f);

        ImGui::PopStyleVar();
        ImGui::End();
    }

    static void
    DrawDebugStatsOverlay2(void)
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

        ImGui::SetNextWindowPos(ImVec2(3.0f, SCREEN_HEIGHT - 3.0f), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.0f);

        if(!ImGui::Begin("ReVC Debug Stats##overlay", nil, flags)){
            ImGui::End();
            return;
        }

        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::SetWindowFontScale(0.80f);

        ImGui::TextUnformatted(kNativeBuildText);

        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::End();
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

        float posY = SCREEN_HEIGHT * 0.56f;
        if(posY < 480.0f)
            posY = 480.0f;
        if(posY > SCREEN_HEIGHT - 220.0f)
            posY = SCREEN_HEIGHT - 220.0f;
        if(posY < 24.0f)
            posY = 24.0f;

        ImGui::SetNextWindowPos(ImVec2(20.0f, posY), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.0f);

        if(!ImGui::Begin("ReVC Debug Stats##overlay", nil, flags)){
            ImGui::End();
            return;
        }

        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::SetWindowFontScale(1.15f);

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
            // gDebugStatsCache.drawCalls = CRenderer::GetFrameDrawCalls();
            // gDebugStatsCache.triangleCount = CRenderer::GetFrameTriangleCount();
            gDebugStatsCache.streamedMiB = BytesToMiB(CStreaming::ms_memoryUsed);
            gDebugStatsCache.streamBudgetMiB = BytesToMiB(CStreaming::ms_memoryAvailable);
            gDebugStatsCache.glIndexMiB = BytesToMiB((size_t)gImGuiIndexBufferSize * sizeof(rw::uint16));
            gDebugStatsCache.glVertexMiB =
                    BytesToMiB((size_t)gImGuiVertexBufferCapacity * sizeof(rw::RWDEVICE::Im2DVertex));
            gDebugStatsCache.updatedMs = nowMs;
        }
        const int32 bits = (int32)(sizeof(void*) * 8);

        ImGui::Text("x64 TEST | FPS: %5.1f",
                    gMeasuredFps);

        ImGui::Text("Calls: %d | Tris: %d | Models: %d | Render: %d",
                    gDebugStatsCache.drawCalls, gDebugStatsCache.triangleCount,
                    gDebugStatsCache.modelsLoaded, gDebugStatsCache.visibleEntities);

        ImGui::Text("Stream: %5.1f/%.1f MB | RAM: %6.1f/%.1f MB",
                    gDebugStatsCache.streamedMiB, gDebugStatsCache.streamBudgetMiB,
                    gDebugStatsCache.rssMiB, gDebugStatsCache.totalRamMiB);

        ImGui::Text("Tex: %5.1f/%.1f MB | Session: %02d:%02d:%02d",
                    gTextureUsedMiB, gTextureBudgetMiB, gDebugStatsCache.sessH,
                    gDebugStatsCache.sessM, gDebugStatsCache.sessS);

        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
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
    io.FontDefault = LoadImGuiFont();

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

    if(!BeginFrame()){
        gTouchCmdCount = 0;
        return;
    }

    DrawTouchWidgets();

    if(gImGuiOverlayVisible && gImGuiStatsVisible)
        DrawDebugStatsOverlay2();
        ///DrawStatsOverlay();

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

void
ImGuiIntegration_TouchReset(void)
{
    gTouchCmdCount = 0;
}

void
ImGuiIntegration_TouchImage(void *texture, float x1, float y1, float x2, float y2,
                            float x3, float y3, float x4, float y4, unsigned int col)
{
    if(texture == nil)
        return;
    TouchCmd *c = PushTouchCmd(TOUCHCMD_IMAGE);
    if(c == nil)
        return;
    c->texture = texture;
    c->p[0] = x1; c->p[1] = y1; c->p[2] = x2; c->p[3] = y2;
    c->p[4] = x3; c->p[5] = y3; c->p[6] = x4; c->p[7] = y4;
    c->col = col;
}

void
ImGuiIntegration_TouchCircle(float cx, float cy, float radius, unsigned int fill, unsigned int outline)
{
    TouchCmd *c = PushTouchCmd(TOUCHCMD_CIRCLE);
    if(c == nil)
        return;
    c->p[0] = cx; c->p[1] = cy; c->p[2] = radius;
    c->col = fill;
    c->col2 = outline;
}

void
ImGuiIntegration_TouchText(float cx, float cy, float pixelSize, const char *text, unsigned int col)
{
    TouchCmd *c = PushTouchCmd(TOUCHCMD_TEXT);
    if(c == nil)
        return;
    c->p[0] = cx; c->p[1] = cy;
    c->size = pixelSize;
    c->col = col;
    strncpy(c->text, text, sizeof(c->text) - 1);
}
