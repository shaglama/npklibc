#ifndef NPKLIBC_SYS_IOCTL_H
#define NPKLIBC_SYS_IOCTL_H
/* Linux x86-64 terminal and descriptor requests. */
#define TIOCSCTTY 0x540e
#define TIOCGPGRP 0x540f
#define TIOCSPGRP 0x5410
#define TIOCGWINSZ 0x5413
#define TIOCSWINSZ 0x5414
#define FIONREAD 0x541b
#define TIOCINQ FIONREAD
#define FIONBIO 0x5421
#define TIOCNOTTY 0x5422
#define TIOCGSID 0x5429
#define TIOCGPTN 0x80045430U
#define TIOCSPTLCK 0x40045431U
#define FIONCLEX 0x5450
#define FIOCLEX 0x5451
#define SIOCATMARK 0x8905
#define SIOCGIFNAME 0x8910
#define SIOCGIFINDEX 0x8933
#include <bits/winsize.h>
#include <bits/features.h>
__NPK_BEGIN
int ioctl(int, unsigned long, ...);
__NPK_END
#endif
