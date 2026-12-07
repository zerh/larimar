/* A T[] of numbers given to C arrives as a pointer to the elements and their count, and C can write in it. */
static int32_t fill_it(uint8_t* items, int32_t length) {
    for (int32_t i = 0; i < length; i++) items[i] = (uint8_t)(65 + i);
    return length;
}
static int64_t total(const int32_t* items, int32_t length) {
    int64_t t = 0;
    for (int32_t i = 0; i < length; i++) t += items[i];
    return t;
}
