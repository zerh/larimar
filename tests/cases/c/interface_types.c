/* A type with fields in a native interface: a struct or a union of C, by value, with only the fields */
/* the program uses (the header gives the layout). Lists of them go to C as arrays. */
typedef struct Point { int x; int y; int hidden; } Point;
typedef union Value { int i; float f; } Value;
static int sum_points(const Point* points, long long count) {
    int s = 0;
    for (long long i = 0; i < count; i++) { s += points[i].x + points[i].y; }
    return s;
}
static void fill_point(Point* p) { p->x = 7; p->y = 8; }
static Point make_point(int x, int y) { Point p = { x, y, 0 }; return p; }
static int bits_of(Value v) { return v.i; }
