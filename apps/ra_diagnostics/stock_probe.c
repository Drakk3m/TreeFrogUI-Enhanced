#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sys/stat.h>
#include <openssl/sha.h>
#include "ra_v1_view.h"
#include "ra_v1_nes.h"

#if defined(__mips__)
_Static_assert(sizeof(void *) == 4 && SYS_memfd_create == 4354, "expected MIPS o32 memfd_create");
#endif

static void status(void)
{
    FILE *fp = fopen("/proc/self/status", "r");
    if (!fp) { printf("proc_status errno=%d\n", errno); return; }
    char line[256];
    while (fgets(line, sizeof line, fp))
        if (!strncmp(line, "Seccomp:", 8) || !strncmp(line, "NoNewPrivs:", 11)) fputs(line, stdout);
    fclose(fp);
    printf("proc_config_gz_readable=%s\n", access("/proc/config.gz", R_OK) ? "no" : "yes");
}

static bool buffer_check(void)
{
    static const unsigned char content[] = {0x4e,0x45,0x53,0x1a,0x1,0x1,0x5a,0xa5};
    long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) return false;
    void *memory = mmap(NULL, (size_t)page, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) { printf("mmap private errno=%d\n", errno); return false; }
    memcpy(memory, content, sizeof content);
    bool ok = mprotect(memory, (size_t)page, PROT_READ) == 0;
    printf("mprotect read-only=%s errno=%d\n", ok ? "yes" : "no", ok ? 0 : errno);
    if (ok) {
        pid_t pid = fork();
        if (pid == 0) {
            struct rlimit zero = {0, 0};
            if (setrlimit(RLIMIT_CORE, &zero)) _exit(97);
            *(volatile unsigned char *)memory = 0;
            _exit(98);
        }
        int state = 0;
        pid_t waited = -1;
        if (pid > 0) do { waited = waitpid(pid, &state, 0); } while (waited < 0 && errno == EINTR);
        ok = pid > 0 && waited == pid && WIFSIGNALED(state) &&
             (WTERMSIG(state) == SIGSEGV || WTERMSIG(state) == SIGBUS) &&
             !memcmp(memory, content, sizeof content);
        printf("protected write rejected=%s signal=%d\n", ok ? "yes" : "no",
               waited > 0 && WIFSIGNALED(state) ? WTERMSIG(state) : 0);
    }
    munmap(memory, (size_t)page);
    return ok;
}

/* Read-only inspection of the actual installed core and contract files. */
static void installed_core(void)
{
    const char *path = "/mnt/sdcard/cubegm/cores/fceumm_libretro.so";
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    struct stat before, after;
    if (fd < 0 || fstat(fd, &before) || !S_ISREG(before.st_mode) ||
        before.st_size <= 0 || before.st_size > 32 * 1024 * 1024) {
        if (fd >= 0) close(fd);
        puts("FCEUmm SHA256: unavailable");
        return;
    }
    SHA256_CTX sha;
    SHA256_Init(&sha);
    unsigned char block[4096], digest[32];
    off_t left = before.st_size;
    while (left > 0) {
        ssize_t got = read(fd, block, left < sizeof block ? (size_t)left : sizeof block);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
        SHA256_Update(&sha, block, got);
        left -= got;
    }
    bool valid = !left && !fstat(fd, &after) && before.st_size == after.st_size &&
                 before.st_mtime == after.st_mtime && before.st_ctime == after.st_ctime;
    close(fd);
    if (!valid) { puts("FCEUmm SHA256: read failed or file changed"); return; }
    SHA256_Final(digest, &sha);
    char hex[65];
    for (unsigned i = 0; i < sizeof digest; ++i)
        snprintf(hex + i * 2, 3, "%02x", digest[i]);
    printf("FCEUmm SHA256=%s\n", hex);
    printf("Approved core digest=%s; live RAM checked only on launch\n",
           ra_v1_nes_provider(hex, 7, RA_V1_NES_RAM_SIZE) ? "yes" : "no");
}

static void contract_status(void)
{
    const char *root = "/mnt/sdcard";
    const char *progress = "/mnt/sdcard/cubegm/enhanced/ra/progress/v1";
    printf("SD access read=%s write-permission=%s\n",
           access(root, R_OK) ? "no" : "yes", access(root, W_OK) ? "no" : "yes");
    static const char sample[] = "0xH10=1";
    printf("rcheevos v12.3.0 native preflight=%s\n",
           ra_v1_nes_trigger_size(sample, sizeof sample - 1, RA_V1_AUTHORIZED_DIRECT) ? "PASS" : "FAIL");
    char player[37];
    bool valid = ra_v1_view_player_id(root, player);
    printf("Contract v1 profile=%s\n", valid ? player : "missing or invalid");
    printf("Snapshot directory read=%s write-permission=%s\n",
           access(progress, R_OK) ? "no" : "yes", access(progress, W_OK) ? "no" : "yes");
    if (valid) {
        int local = ra_v1_view_total(root, false);
        int diagnostic = ra_v1_view_total(root, true);
        printf("Validated durable local count=%d diagnostic=%d (-1 unknown)\n", local, diagnostic);
        struct ra_v1_view reference;
        if (ra_v1_view_open(root, "/mnt/sdcard/roms/FC/r36sx_treasure_trail.nes", &reference)) {
            printf("Treasure Trail definitions=%u durable=%u progress_known=%s\n",
                   reference.count, reference.unlocked, reference.known ? "yes" : "no");
            ra_v1_view_close(&reference);
        } else puts("Treasure Trail package is unavailable or invalid.");
    }
    if (!valid) puts("ACTION: Select or create a player in ROM Studio; export through Review Changes / Apply.");
    puts("Storage probe used read-only access; no snapshot was written.");
}

int main(void)
{
    struct utsname system;
    if (!uname(&system)) printf("stock probe kernel=%s machine=%s\n", system.release, system.machine);
    printf("pointer_bits=%zu memfd_create_syscall=%ld\n", sizeof(void *) * 8, (long)SYS_memfd_create);
    long pid = syscall(SYS_getpid);
    printf("control syscall getpid=%s\n", pid == getpid() ? "correct" : "unexpected");
    int fd = (int)syscall(SYS_memfd_create, "r36sx-stock-probe", 3U);
    int reason = fd < 0 ? errno : 0;
    printf("memfd_create raw-number probe fd=%d errno=%d (%s)\n", fd, reason, strerror(reason));
    if (fd >= 0) close(fd);
    status();
    printf("private buffer protection=%s\n", buffer_check() ? "available" : "unavailable");
    installed_core();
    contract_status();
    puts("Buffer probe does not authorize a core or change the seal verdict.");
    return 0;
}
