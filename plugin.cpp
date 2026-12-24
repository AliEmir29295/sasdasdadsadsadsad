// ListPerm - TeamSpeak 3 client plugin (Windows)
// /list  ->  kendine b_virtualserver_client_permission_list permini verir
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstring>
#include <mutex>
#include <set>
#include <string>

#include "teamspeak/public_errors.h"
#include "teamspeak/public_errors_rare.h"
#include "teamspeak/public_definitions.h"
#include "teamspeak/public_rare_definitions.h"
#include "plugin_definitions.h"
#include "ts3_functions.h"

#define EXPORT extern "C" __declspec(dllexport)

#ifndef PLUGIN_API_VERSION
#define PLUGIN_API_VERSION 26
#endif

static const char* PERM = "b_virtualserver_client_permission_list";

static struct TS3Functions ts3;
static std::string g_pluginID = "listperm";
static std::mutex g_mx;
static std::set<std::string> g_pending;   // cevabi beklenen istekler

static void say(const std::string& s) {
    ts3.printMessageToCurrentTab(("[ListPerm] " + s).c_str());
}

static void giveSelf(uint64 sch) {
    anyID myID = 0;
    uint64 dbid = 0;
    if (!sch || ts3.getClientID(sch, &myID) != 0 ||
        ts3.getClientVariableAsUInt64(sch, myID, CLIENT_DATABASE_ID, &dbid) != 0 || !dbid) {
        say("DB ID alinamadi. Sunucuya bagli oldugundan emin ol.");
        return;
    }

    unsigned int pid = 0;
    if (ts3.getPermissionIDByName(sch, PERM, &pid) != 0 || !pid) {
        say("Perm ID bulunamadi.");
        return;
    }

    char rc[128] = {0};
    ts3.createReturnCode(g_pluginID.c_str(), rc, sizeof(rc));
    {
        std::lock_guard<std::mutex> l(g_mx);
        g_pending.insert(rc);
    }

    int value = 1, skip = 0;
    if (ts3.requestClientAddPerm(sch, dbid, &pid, &value, &skip, 1, rc) != 0) {
        {
            std::lock_guard<std::mutex> l(g_mx);
            g_pending.erase(rc);
        }
        say("Istek gonderilemedi.");
    }
}

static int handleResult(const char* rc, unsigned int error, const char* msg) {
    if (!rc || !*rc) return 0;
    {
        std::lock_guard<std::mutex> l(g_mx);
        if (!g_pending.erase(rc)) return 0;
    }
    if (error == 0) say(std::string(PERM) + " kendine verildi.");
    else            say(std::string("Perm verilemedi: ") + (msg ? msg : "?"));
    return 1;
}

EXPORT const char* ts3plugin_name()        { return "ListPerm"; }
EXPORT const char* ts3plugin_version()     { return "1.0.0"; }
EXPORT int         ts3plugin_apiVersion()  { return PLUGIN_API_VERSION; }
EXPORT const char* ts3plugin_author()      { return "MassGroup"; }
EXPORT const char* ts3plugin_description() { return "/list yazinca kendine client permission list permini verir."; }

EXPORT void ts3plugin_setFunctionPointers(const struct TS3Functions funcs) { ts3 = funcs; }
EXPORT void ts3plugin_registerPluginID(const char* id) { if (id && *id) g_pluginID = id; }
EXPORT int  ts3plugin_init() { return 0; }
EXPORT void ts3plugin_shutdown() {}

EXPORT const char* ts3plugin_commandKeyword() { return "list"; }

// 0 = komut islendi, 1 = islenmedi
EXPORT int ts3plugin_processCommand(uint64 sch, const char*) {
    giveSelf(sch);
    return 0;
}

EXPORT int ts3plugin_onServerErrorEvent(uint64, const char* errorMessage, unsigned int error, const char* returnCode, const char*) {
    return handleResult(returnCode, error, errorMessage);
}

EXPORT int ts3plugin_onServerPermissionErrorEvent(uint64, const char* errorMessage, unsigned int error, const char* returnCode, unsigned int) {
    return handleResult(returnCode, error ? error : 1, errorMessage);
}
