/*
 * runtime.map: the hash of the texts that key a map (V[String]) or a Table; the rest of a map is written
 * per value type by the compiler.
 * Part of the runtime: the compiler copies into a program the C of here that it uses.
 */

/* ---- runtime: hashing keys --------------------------------------------- */

/* Each map and table has its own seed, made from a secret of the process (taken from the system's
   randomness the first time one is needed) and the map's address. Keys are hashed with a fast hash; when
   an insertion has to look at too many slots, which data does not do by chance but chosen keys can (an
   attacker filling a server's table, "hash flooding"), the map turns to SipHash-1-3 with its seed as the
   key, which no one can predict, and stays so. */

static uint64_t lar_hash_secret[2];
static int lar_hash_ready;

#if defined(_WIN32) && !defined(__TINYC__)
int __cdecl rand_s(unsigned int* value);               /* the CRT's, from the system's randomness */
#endif

static inline uint64_t lar_hash_mix(uint64_t h) {
    h ^= h >> 32; h *= 0xd6e8feb86659fd93ULL;
    h ^= h >> 32; h *= 0xd6e8feb86659fd93ULL;
    h ^= h >> 32;
    return h;
}

static void lar_hash_start(void) {
    uint64_t k[2] = { 0, 0 };
    int got = 0;
#if defined(_WIN32) && !defined(__TINYC__)
    unsigned int r[4];
    got = rand_s(&r[0]) == 0 && rand_s(&r[1]) == 0 && rand_s(&r[2]) == 0 && rand_s(&r[3]) == 0;
    if (got) { k[0] = ((uint64_t)r[0] << 32) | r[1]; k[1] = ((uint64_t)r[2] << 32) | r[3]; }
#elif !defined(_WIN32)
    FILE* f = fopen("/dev/urandom", "rb");
    if (f) {
        got = fread(k, sizeof k, 1, f) == 1;
        fclose(f);
    }
#endif
    /* without the system's randomness: where the system placed things, which changes from run to run */
    int here = 0;
    void* block = malloc(16);
    uint64_t mixed = lar_hash_mix((uint64_t)(uintptr_t)&here ^ ((uint64_t)(uintptr_t)block << 7)
        ^ ((uint64_t)(uintptr_t)&lar_hash_secret << 13));
    free(block);
    if (!got) { k[0] = mixed; k[1] = lar_hash_mix(mixed + 0x9E3779B97F4A7C15ULL); }
    lar_hash_secret[0] = k[0];
    lar_hash_secret[1] = k[1];
    lar_hash_ready = 1;
}

/* The seed of a new map or table at `self`. */
static inline uint64_t lar_hash_seed(const void* self) {
    if (!lar_hash_ready) lar_hash_start();
    return lar_hash_mix(lar_hash_secret[0] ^ (uint64_t)(uintptr_t)self);
}

/* A fast hash, 8 bytes at a time. */
static inline uint64_t lar_hash_fast(const uint8_t* p, int32_t n, uint64_t seed) {
    uint64_t h = seed ^ ((uint64_t)(uint32_t)n * 0x9E3779B97F4A7C15ULL);
    while (n >= 8) {
        uint64_t w;
        memcpy(&w, p, 8);
        h = (h ^ w) * 0xbf58476d1ce4e5b9ULL;
        h ^= h >> 31;
        p += 8;
        n -= 8;
    }
    if (n > 0) {                       /* the last 1 to 7 bytes, read without a loop (as wyhash does) */
        uint64_t w;
        if (n >= 4) {
            uint32_t a, b;
            memcpy(&a, p, 4);
            memcpy(&b, p + n - 4, 4);
            w = ((uint64_t)a << 32) | b;
        } else {
            w = ((uint64_t)p[0] << 16) | ((uint64_t)p[n >> 1] << 8) | p[n - 1];
        }
        h = (h ^ w) * 0xbf58476d1ce4e5b9ULL;
        h ^= h >> 31;
    }
    return lar_hash_mix(h);
}

#define LAR_ROTL64(x, b) (uint64_t)(((x) << (b)) | ((x) >> (64 - (b))))
#define LAR_SIPROUND do { \
    v0 += v1; v1 = LAR_ROTL64(v1, 13); v1 ^= v0; v0 = LAR_ROTL64(v0, 32); \
    v2 += v3; v3 = LAR_ROTL64(v3, 16); v3 ^= v2; \
    v0 += v3; v3 = LAR_ROTL64(v3, 21); v3 ^= v0; \
    v2 += v1; v1 = LAR_ROTL64(v1, 17); v1 ^= v2; v2 = LAR_ROTL64(v2, 32); } while (0)

/* SipHash with c rounds per 8 bytes and d at the end (SipHash-1-3: c = 1, d = 3). */
static uint64_t lar_siphash(const uint8_t* in, int32_t length, uint64_t k0, uint64_t k1, int c, int d) {
    uint64_t v0 = 0x736f6d6570736575ULL ^ k0, v1 = 0x646f72616e646f6dULL ^ k1;
    uint64_t v2 = 0x6c7967656e657261ULL ^ k0, v3 = 0x7465646279746573ULL ^ k1;
    size_t n = (size_t)length;
    const uint8_t* end = in + (n - n % 8);
    uint64_t b = (uint64_t)n << 56;
    for (; in != end; in += 8) {
        uint64_t m = (uint64_t)in[0] | ((uint64_t)in[1] << 8) | ((uint64_t)in[2] << 16) | ((uint64_t)in[3] << 24)
            | ((uint64_t)in[4] << 32) | ((uint64_t)in[5] << 40) | ((uint64_t)in[6] << 48) | ((uint64_t)in[7] << 56);
        v3 ^= m;
        for (int i = 0; i < c; i++) LAR_SIPROUND;
        v0 ^= m;
    }
    for (size_t i = 0; i < n % 8; i++) b |= (uint64_t)in[i] << (8 * i);
    v3 ^= b;
    for (int i = 0; i < c; i++) LAR_SIPROUND;
    v0 ^= b;
    v2 ^= 0xff;
    for (int i = 0; i < d; i++) LAR_SIPROUND;
    return v0 ^ v1 ^ v2 ^ v3;
}

/* The hash of key s in a map with this seed; 0 and 1 mark an empty and a removed slot, so it is never one of them. */
static inline uint32_t lar_map_hash(LarString s, uint64_t seed, bool secure) {
    uint64_t h = secure ? lar_siphash((const uint8_t*)s.ptr, s.len, seed ^ lar_hash_secret[1], LAR_ROTL64(seed, 29) ^ lar_hash_secret[0], 1, 3)
                        : lar_hash_fast((const uint8_t*)s.ptr, s.len, seed);
    uint32_t r = (uint32_t)(h ^ (h >> 32));
    return r < 2 ? r + 2 : r;
}

/* Looking at more slots than this to insert a key is not chance: chosen keys (or, in a map more than half
   full, maybe chance; then it grows first). */
#ifndef LAR_MAP_PROBES
#define LAR_MAP_PROBES 128
#endif
