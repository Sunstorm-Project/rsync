/* Build with the target flags. Run in a private, empty test directory.
 * Never invent a no-follow flag on targets where open ignores it. */
#include <sys/types.h>
#ifdef __sun
/* Old Sunstorm fcntl.h overlays advertised a flag missing in the vendor
 * sys/fcntl.h ABI. Reject that environment even when it compiles rsync. */
#include <sys/fcntl.h>
#ifndef O_NOFOLLOW
#define RSYNC_SUN_MISSING_KERNEL_NOFOLLOW 1
#endif
#endif
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>

#if defined(RSYNC_SUN_MISSING_KERNEL_NOFOLLOW) || !defined(AT_FDCWD) || !defined(O_DIRECTORY) || !defined(O_NOFOLLOW) || !O_NOFOLLOW
#ifdef RSYNC_DIAGNOSTIC
int main(void)
{
    fprintf(stderr, "UNSUPPORTED: rsync requires directory-relative opens and atomic O_NOFOLLOW\n");
    return 77;
}
#else
#error "rsync requires directory-relative opens and atomic O_NOFOLLOW"
#endif
#else
static int check_open(int dir, const char *name, int flags, int is_link)
{
    int fd = dir == -1 ? open(name, flags | O_NOFOLLOW)
                       : openat(dir, name, flags | O_NOFOLLOW);
    if (fd >= 0) {
        close(fd);
        return !is_link;
    }
    return is_link && (errno == ELOOP || errno == EMLINK
#ifdef EFTYPE
        || errno == EFTYPE
#endif
    );
}

int main(void)
{
    int d, fd, ok, i;
    struct stat st, alias, second;
    /* Keep all fixtures, including truncation tests, inside a new directory. */
    if (mkdir("nofollow-check", 0700) || chdir("nofollow-check"))
        return 2;
    d = open(".", O_RDONLY | O_DIRECTORY);
    if (d < 0 || mkdir("dir", 0700))
        return 2;
    fd = open("data", O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0 || write(fd, "x", 1) != 1 || close(fd)
        || symlink("data", "alias") || symlink("dir", "dirlink"))
        return 2;
    ok = 1;
    for (i = 0; i < 2; ++i) {
        int base = i ? d : -1;
        ok &= check_open(base, "data", O_RDONLY, 0);
        ok &= check_open(base, "dir", O_RDONLY | O_DIRECTORY, 0);
        ok &= check_open(base, "alias", O_RDONLY, 1);
        ok &= check_open(base, "alias", O_WRONLY | O_TRUNC, 1);
        ok &= check_open(base, "dirlink", O_RDONLY, 1);
    }
    ok &= stat("data", &st) == 0 && st.st_size == 1;
    /* do_link_at uses flags 0 and requires the source symlink itself.
     * A successful call alone is insufficient on Solaris 7. */
    if (linkat(d, "alias", d, "second", 0) != 0) {
        perror("linkat without following source");
        ok = 0;
    } else {
        if (lstat("alias", &alias) || lstat("second", &second)
            || !S_ISLNK(second.st_mode) || alias.st_dev != second.st_dev
            || alias.st_ino != second.st_ino) {
            fputs("FAIL: linkat did not preserve source symlink identity\n", stderr);
            ok = 0;
        }
        if (unlink("second"))
            return 2;
    }
    close(d);
    if (unlink("alias") || unlink("dirlink") || unlink("data")
        || rmdir("dir") || chdir("..") || rmdir("nofollow-check"))
        return 2;
    puts(ok ? "PASS: no-follow open, openat and linkat" : "FAIL: no-follow semantics unavailable");
    return !ok;
}
#endif
