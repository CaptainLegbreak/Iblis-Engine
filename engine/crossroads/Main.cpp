// crossroads: the lobby server's program (docs/CROSSROADS.md).
#include "Server.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

static volatile std::sig_atomic_t gbStop = 0;
static void OnSignal(int) { gbStop = 1; }

int main(int argc, char** argv)
{
    crossroads::Options tOptions;
    bool bKindsGiven = false, bDescriptionGiven = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string sArg = argv[i];
        const bool bValue = i + 1 < argc;
        if (sArg == "--port" && bValue)
            tOptions.nPort = std::atoi(argv[++i]);
        else if (sArg == "--data" && bValue)
            tOptions.sData = argv[++i];
        else if (sArg == "--name" && bValue)
            tOptions.sName = argv[++i];
        else if (sArg == "--motd" && bValue)
            tOptions.sMotd = argv[++i];
        else if (sArg == "--realm" && bValue)
            tOptions.sRealm = argv[++i];
        else if (sArg == "--realm-port" && bValue)
            tOptions.nRealmPort = std::atoi(argv[++i]);
        else if (sArg == "--link-port" && bValue)
            tOptions.nLinkPort = std::atoi(argv[++i]);
        else if (sArg == "--link-key" && bValue)
            tOptions.sLinkKey = argv[++i];
        else if (sArg == "--characters" && bValue)
        {
            const std::string sKinds = argv[++i];
            tOptions.eCharacters = sKinds == "open" ? crossroads::Options::OpenCharacters : crossroads::Options::RealmCharacters;
            bKindsGiven = true;
        }
        else if (sArg == "--realm-description" && bValue)
        {
            tOptions.sRealmDescription = argv[++i];
            bDescriptionGiven = true;
        }
        else if (sArg == "--log")
            tOptions.bLog = true;
        else if (sArg == "--local")
            tOptions.bLocalOnly = true;
        else
        {
            std::fprintf(stderr, "usage: crossroads [--port 6112] [--realm-port PORT] [--realm NAME] [--link-port PORT] [--link-key KEY] [--characters realm|open] [--realm-description TEXT] [--data FOLDER] [--name NAME] [--motd TEXT] [--log] [--local]\n");
            return 2;
        }
    }
    // The realm list says which characters a realm plays (C11).
    if (bKindsGiven && !bDescriptionGiven)
        tOptions.sRealmDescription = tOptions.eCharacters == crossroads::Options::OpenCharacters ? "Open: your own characters, kept on your computer"
            : "Characters kept on this server";
    crossroads::Server tServer(tOptions);
    if (!tServer.Listen())
    {
        std::fprintf(stderr, "crossroads: can't listen on port %d\n", tOptions.nPort);
        return 1;
    }
    std::printf("crossroads %s: \"%s\" on port %d\n", crossroads::kVersion, tOptions.sName.c_str(), tServer.Port());
    std::fflush(stdout);
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);
    while (!gbStop)
        tServer.Poll(250);
    return 0;
}
