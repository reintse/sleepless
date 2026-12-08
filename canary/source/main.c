// sleepless canary: the smallest possible module. When loaded it writes one
// file and returns. sleepless loads it into the PS4 home screen before the
// real tracker, to check that loading works there and that the home screen
// may write to /data. It uses only kernel calls, no C library.

#include <stdint.h>
#include <stddef.h>
#include <orbis/libkernel.h>

#define SL_O_WRONLY 0x0001
#define SL_O_CREAT  0x0200
#define SL_O_TRUNC  0x0400

int32_t __attribute__((weak)) __attribute__((visibility("hidden"))) module_start(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    static const char text[] = "canary ran\n";
    sceKernelMkdir("/data/sleepless", 0777);
    int fd = sceKernelOpen("/data/sleepless/canary.txt", SL_O_WRONLY | SL_O_CREAT | SL_O_TRUNC, 0777);
    if (fd >= 0)
    {
        sceKernelWrite(fd, text, sizeof(text) - 1);
        sceKernelClose(fd);
    }
    return 0;
}

int32_t __attribute__((weak)) __attribute__((visibility("hidden"))) module_stop(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    return 0;
}
