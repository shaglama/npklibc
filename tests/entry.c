#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv, char **envp)
{
    if (argc != 3 || argv[argc] || strcmp(argv[1], "check") || argv[2][0])
        return 1;
    if (envp != environ || !envp[0] || strcmp(envp[0], "PROBE=ok") || envp[1])
        return 2;
    if (close(-1) != -1 || errno != EBADF)
        return 3;
    char buf[32];
    if (read(-1, buf, 1) != -1 || errno != EBADF)
        return 4;
    if (write(-1, buf, 1) != -1 || errno != EBADF)
        return 5;
    errno = EDOM;
    ssize_t n = read(0, buf, sizeof buf);
    if (n != 5 || errno != EDOM || write(1, buf, n) != n || errno != EDOM)
        return 6;
    if (read(0, buf, 1) != 0 || close(0) || read(0, buf, 1) != -1 || errno != EBADF)
        return 7;
    return 37;
}
