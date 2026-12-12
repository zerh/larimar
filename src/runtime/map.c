/*
 * runtime.map: what every map (V[String]) uses; the rest is written per value type by the compiler.
 * Part of the runtime: the compiler copies into a program the C of here that it uses.
 */

/* ---- runtime: maps ------------------------------------------------------ */

/* FNV-1a of the key; 0 and 1 mark an empty and a removed slot, so a hash is never one of them. */
static inline uint32_t lar_map_hash(LarString s) {
    uint32_t h = 2166136261u;
    for (int32_t i = 0; i < s.len; i++) { h ^= (uint8_t)s.ptr[i]; h *= 16777619u; }
    return h < 2 ? h + 2 : h;
}
