/* Better Movement, compiled as it is for the manager form, inside the test of both mods */
#include <windows.h>
unsigned char *TestExe(void);
#define DM_EXE() TestExe()
#define CreateThread(a, b, c, d, e, f) ((HANDLE)0)          /* no mod thread in the test */
#define DllMain BM_DllMain
#define DesorusMods_ModInit BM_ModInit
#include "better_movement.c"
