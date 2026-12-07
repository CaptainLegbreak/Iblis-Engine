// engine/platform/CrossroadsClient.cpp's checks (client_test.sh): the server list file, each server's status, the
// gateway list in BNGatewayAccess's format, the address's port, and the rename. Built for Windows; run under Wine
// beside a crossroads server.
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

extern "C" int IBLIS_CrossroadsGatewayList(const char** ppList, int* pnSize);
extern "C" void IBLIS_CrossroadsSetCurrent(int nGateway);
extern "C" void IBLIS_CrossroadsSplitAddress(char* szAddress, int nSize);
extern "C" int IBLIS_CrossroadsPort();
extern "C" const wchar_t* IBLIS_CrossroadsRename(unsigned short nIndex, const wchar_t* pText);

static int gnFailed = 0, gnPassed = 0;
static void Check(bool b, const char* szWhat)
{
    std::printf("  %s  %s\n", b ? "ok" : "FAIL", szWhat);
    (b ? gnPassed : gnFailed)++;
}

int main()
{
    const char* p = nullptr;
    int n = 0;
    Check(IBLIS_CrossroadsGatewayList(&p, &n) == 1 && n > 0, "the list is built");
    std::vector<std::string> a;
    for (int i = 0; i < n;)
    {
        a.push_back(p + i);
        i += static_cast<int>(a.back().size()) + 1;
    }
    // "1000", "NN", then address, "0", name per server, then the empty string that ends it.
    Check(a.size() >= 3 && a[0] == "1000" && a.back().empty() && (a.size() - 3) % 3 == 0, "BNGatewayAccess's format: version, current, triples, end");
    Check(a.size() == 3 + 3 * 3, "three servers from Crossroads.txt");
    Check(a[1] == "02", "the current server from the file (current 2)");
    Check(a[2] == "127.0.0.1:" PORT && a[3] == "0", "the first server's address and time zone");
    Check(a[4].find("Test Server") == 0 && a[4].find(" (0 on, ") != std::string::npos, "a live server's name carries its users and ping");
    Check(a[5] == "127.0.0.1:1" && a[7].find(" (offline)") != std::string::npos, "a dead server says offline");
    Check(a[10].find("Third") == 0, "the third server");

    char sz[256] = "127.0.0.1:" PORT;
    IBLIS_CrossroadsSplitAddress(sz, sizeof(sz));
    Check(!std::strcmp(sz, "127.0.0.1") && IBLIS_CrossroadsPort() == std::atoi(PORT), "\"host:port\" gives the host, and the port for the connection");
    std::strcpy(sz, "crossroads.example");
    IBLIS_CrossroadsSplitAddress(sz, sizeof(sz));
    Check(!std::strcmp(sz, "crossroads.example") && IBLIS_CrossroadsPort() == 6112, "no port is 6112");

    IBLIS_CrossroadsSetCurrent(3);
    FILE* f = std::fopen("Crossroads.txt", "rb");
    char aText[2048] = {};
    std::fread(aText, 1, sizeof(aText) - 1, f);
    std::fclose(f);
    Check(std::strstr(aText, "current 3") && std::strstr(aText, "Test Server\t127.0.0.1:" PORT), "a new pick is written back, the servers kept");

    const wchar_t* s1 = L"Connect to Battle.net";
    const wchar_t* r1 = IBLIS_CrossroadsRename(5, s1);
    Check(!std::wcscmp(r1, L"Connect to Crossroads"), "Battle.net becomes Crossroads");
    Check(IBLIS_CrossroadsRename(5, s1) == r1, "the copy is kept for the string");
    const wchar_t* s2 = L"BATTLE.NET and battle.net";
    Check(!std::wcscmp(IBLIS_CrossroadsRename(6, s2), L"CROSSROADS and crossroads"), "each case form");
    Check(!std::wcscmp(IBLIS_CrossroadsRename(8, L"Gateway: USEast"), L"Server: USEast"), "a gateway is a server");
    const wchar_t* s3 = L"Single Player";
    Check(IBLIS_CrossroadsRename(7, s3) == s3, "a string without it is the game's own");
    std::printf("%d passed, %d failed\n", gnPassed, gnFailed);
    return gnFailed != 0;
}
