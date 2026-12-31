#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; ++i) {
        int fd = open(argv[i], O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
        if (fd < 0) {
            perror(argv[i]);
            continue;
        }
        struct stat st;
        if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode)) {
            int result = posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
            printf("%s bytes=%lld result=%s\n", argv[i], (long long)st.st_size,
                   result ? strerror(result) : "accepted");
        }
        close(fd);
    }
    return 0;
}
