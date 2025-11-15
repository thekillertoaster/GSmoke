#include <GarrysMod/Lua/Interface.h>
#include "gsmoke/module.hpp"
#include <nvflow/NvFlow.h>
#include <nvflow/NvFlowContext.h>
#include <nvflowext/NvFlowLoader.h>
#include <nvflowext/NvFlowExt.h>
#include <string>
#include <vector>

#pragma clang diagnostic push
#pragma ide diagnostic ignored "ConstantFunctionResult"

using namespace GarrysMod;

//region - Static Globals
static NvFlowLoader           g_loader{};
static NvFlowContextInterface g_ctxIface{};
static NvFlowDeviceManager*   g_devMgr  = nullptr;
static NvFlowDevice*          g_device  = nullptr;
static NvFlowDeviceQueue*     g_queue   = nullptr;
static NvFlowGrid*            g_grid    = nullptr;
static NvFlowGridParamsNamed* g_params  = nullptr;

static GarrysMod::Lua::ILuaBase* g_luaBase = nullptr;

static std::vector<FlowPoint> g_points;  // TODO: This is mostly for testing and will be removed
//endregion

//region - Helper Functions
static HMODULE GetThisModule() {
    HMODULE h = nullptr;
    GetModuleHandleExA(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCSTR) &GetThisModule,
            &h
    );
    return h;
}

static void AddSearchPath() {
    HMODULE mod = GetThisModule();
    char path[MAX_PATH];
    GetModuleFileNameA(mod, path, MAX_PATH);

    std::string dir(path);
    size_t slash = dir.find_last_of("\\/");
    dir = dir.substr(0, slash + 1);   // EXACT directory where this module lives

    SetDllDirectoryA(dir.c_str());
}

static void flowLog(const char *s, void *) {
    gm_print(g_luaBase, (std::string("[GSmoke] - [NvFlow] ") + s).c_str());
}

static int initNVFlowDevice() {
    NvFlowBool32 validation = NV_FLOW_FALSE;
    g_devMgr = g_loader.deviceInterface.createDeviceManager(validation, nullptr, 0u);

    NvFlowDeviceDesc desc    = {};
    desc.deviceIndex         = 0;
    desc.enableExternalUsage = NV_FLOW_FALSE;
    desc.logPrint            = nullptr;

    g_device = g_loader.deviceInterface.createDevice(g_devMgr, &desc);
    if (!g_device) {
        gm_print(g_luaBase, "[GSmoke] NvFlowLoaderCreateDevice FAILED");
        return 0;
    }
    g_queue = g_loader.deviceInterface.getDeviceQueue(g_device);

    NvFlowContextInterface_duplicate(
            &g_ctxIface,
            g_loader.deviceInterface.getContextInterface(g_queue)
    );

    gm_print(g_luaBase, "[GSmoke] NvFlow device and context created.");
    return 1;
}

static void createGridParamsNamed() {
    gm_print(g_luaBase, "[GSmoke] Creating NvFlow grid...");

    NvFlowContext *ctx = g_loader.deviceInterface.getContext(g_queue);
    NvFlowGridDesc gridDesc = NvFlowGridDesc_default;
    gridDesc.maxLocations = 512;

    gm_print(g_luaBase, "[GSmoke] About to call createGrid...");

    g_grid = g_loader.gridInterface.createGrid(
            &g_ctxIface, ctx,
            &g_loader.opList, &g_loader.extOpList,
            &gridDesc
    );

    gm_print(g_luaBase, "[GSmoke] createGrid returned");

    gm_print(g_luaBase, "[GSmoke] About to create grid params...");

    g_params = g_loader.gridParamsInterface.createGridParamsNamed("flow_gmod");

    gm_print(g_luaBase, "[GSmoke] createGridParamsNamed returned");
}
//endregion

//region - GSmoke.DoSelfTest()
LUA_FUNCTION(GS_DoSelfTest)
{
    gm_print(g_luaBase, "[GSmoke] Running NVFlow self test...");

    // start timer
    DWORD startTime = GetTickCount();

    // Load flow's DLLs and root interface
    NvFlowLoaderInit(&g_loader, flowLog, nullptr);
    if (!g_loader.module_nvflow || !g_loader.module_nvflowext) {
        gm_print(g_luaBase, "[GSmoke] NvFlowLoaderInit FAILED (missing [nvflow.dll,nvflowext.dll]?)");
        return 0;
    }

    gm_print(g_luaBase, "[GSmoke] NvFlowLoaderInit succeeded.");

    if(!initNVFlowDevice()) {
        gm_print(g_luaBase, "[GSmoke] initNVFlowDevice FAILED");
        return 0;
    }

    createGridParamsNamed();

    if (g_grid && g_params) {
        gm_print(g_luaBase, "[GSmoke] NvFlow grid and params created.");
    } else {
        gm_print(g_luaBase, "[GSmoke] NvFlow grid or params creation FAILED.");
        return 0;
    }

    // end timer
    DWORD endTime = GetTickCount();
    DWORD elapsed = endTime - startTime;
    gm_print(g_luaBase, (std::string("[GSmoke] NVFlow self test completed in ") + std::to_string(elapsed) + " ms.").c_str());

    return 1;
}
//endregion

GMOD_MODULE_OPEN()
{
    g_luaBase = LUA;  // TODO: is this the best way?

    //region - Adjust DLL Search Path
    gm_print(g_luaBase, "[GSmoke] Adjusting DLL search path.");
    AddSearchPath();
    //endregion

    //region - Create Functions
    gm_print(g_luaBase, "[GSmoke] Creating functions");
    LUA->PushSpecial(GarrysMod::Lua::SPECIAL_GLOB);
    LUA->CreateTable();

    LUA->PushCFunction(GS_DoSelfTest);
    LUA->SetField(-2, "DoSelfTest");  // GSmoke.DoSelfTest()

    LUA->SetField(-2, "GSmoke");
    LUA->Pop();
    //endregion

    return 0;
}

GMOD_MODULE_CLOSE()
{
    gm_print(g_luaBase, "[GSmoke] Shutting down.");

    //region - Cleanup NvFlow resources
    if (g_queue) {
        // Flush & wait idle before destroying resources
        g_loader.deviceInterface.waitIdle(g_queue);
        if (g_grid) {
            NvFlowContext *ctx = g_loader.deviceInterface.getContext(g_queue);
            g_loader.gridInterface.destroyGrid(ctx, g_grid);
            g_grid = nullptr;
        }
        if (g_params) {
            g_loader.gridParamsInterface.destroyGridParamsNamed(g_params);
            g_params = nullptr;
        }
        NvFlowUint64 f = 0;
        g_loader.deviceInterface.flush(g_queue, &f, nullptr, nullptr);
        g_loader.deviceInterface.waitIdle(g_queue);
        if (g_device && g_devMgr) {
            g_loader.deviceInterface.destroyDevice(g_devMgr, g_device);
            g_loader.deviceInterface.destroyDeviceManager(g_devMgr);
        }
    }
    NvFlowLoaderDestroy(&g_loader);
    //endregion

    g_luaBase = nullptr;  // goodbye

    return 0;
}
