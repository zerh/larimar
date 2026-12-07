/* The C of std.io.files.windows: copied into the program by its native interface. */

/* WindowsFolders */
typedef struct LarFind { HANDLE h; WIN32_FIND_DATAA data; int pending; } LarFind;
