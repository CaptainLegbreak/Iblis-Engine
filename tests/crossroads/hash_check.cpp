// The server's broken SHA-1 against the client's own BNDOWNLOAD_HashBuffer, compiled from Source/ (hash_check.sh).
#include "Crossroads.h"
#include <cstdio>
#include <cstring>
#include <random>
void BNDOWNLOAD_HashBuffer(void* pDigest, const void* pData, unsigned int nSize);
int main() {
    std::mt19937 r(7); int bad = 0, n = 0;
    for (unsigned len : {0u,1u,5u,8u,19u,20u,28u,55u,63u,64u,65u,127u,128u,200u,255u}) for (int k = 0; k < 40; ++k) {
        unsigned char buf[256]; for (unsigned i = 0; i < len; ++i) buf[i] = (unsigned char)r();
        unsigned char a[20]; BNDOWNLOAD_HashBuffer(a, buf, len);
        crossroads::Digest d = crossroads::BrokenSha1(buf, len);
        bad += memcmp(a, d.a, 20) != 0; ++n;
    }
    unsigned char p[20]; BNDOWNLOAD_HashBuffer(p, "password", 8);
    printf("%d of %d differ; hash(\"password\") client %02x%02x%02x%02x server %s\n", bad, n, p[0],p[1],p[2],p[3], crossroads::Hex(crossroads::BrokenSha1("password",8)).substr(0,8).c_str());
    return bad != 0;
}
