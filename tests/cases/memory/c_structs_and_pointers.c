/* Structs de C por valor en listas. */
typedef struct Rect { float w, h; } Rect;
static float area(Rect r) { return r.w * r.h; }
