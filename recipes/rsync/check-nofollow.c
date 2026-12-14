/* Build with the target flags. Run in a private, empty test directory.
 * Never invent a no-follow flag on targets where open ignores it. */
#include <sys/types.h>
#ifdef __sun
/* Old Sunstorm fcntl.h overlays advertised a flag missing in the vendor
 * sys/fcntl.h ABI. Reject that environment even when it compiles rsync. */
#include <sys/fcntl.h>
#ifdef SST_REQUIRE_VFS
#include <sst_vfs.h>
#if SST_VFS_API != 2
#error "SSTvfs ABI mismatch"
#endif
#endif
#ifndef O_NOFOLLOW
#define RSYNC_SUN_MISSING_KERNEL_NOFOLLOW 1
#endif
#endif
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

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
#define MUST(expr) do { if (!(expr)) { fprintf(stderr,"check failed: %s (errno %d)\n", #expr, errno); return 1; } } while (0)
static int rejects(int parent, const char *name, int flags) {
    int fd = openat(parent, name, flags | O_NOFOLLOW, 0600);
    if (fd >= 0) { close(fd); return 0; }
    return errno == ELOOP || errno == EMLINK ||
        ((flags & O_DIRECTORY) && errno == ENOTDIR);
}
static int check_held_parent(void)
{
    int parent, sub, file, check;
    struct stat a, b;
    char buf[4];
    MUST(mkdir("base",0700)==0);
    parent=open("base",O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    MUST(parent>=0);
    MUST(mkdir("base/sub",0700)==0);
    MUST(symlink("sub","base/link")==0);
    MUST(rename("base","renamed")==0);
    MUST(rejects(parent,"link",O_RDONLY|O_DIRECTORY));
    sub=openat(parent,"sub",O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    MUST(sub>=0);
    file=openat(sub,"file",O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    MUST(file>=0 && write(file,"data",4)==4 && fstat(file,&a)==0);
    MUST(symlink("file","renamed/sub/alias")==0);
    MUST(symlink("absent","renamed/sub/dangling")==0);
    MUST(rejects(sub,"alias",O_RDONLY));
    MUST(rejects(sub,"alias",O_RDWR));
    MUST(rejects(sub,"alias",O_WRONLY|O_TRUNC));
    MUST(rejects(sub,"dangling",O_WRONLY|O_CREAT));
    MUST(lstat("renamed/sub/absent",&b)==-1 && errno==ENOENT);
    check=openat(sub,"file",O_RDONLY|O_NOFOLLOW);
    MUST(check>=0 && fstat(check,&b)==0 && b.st_dev==a.st_dev && b.st_ino==a.st_ino);
    MUST(read(check,buf,4)==4 && !memcmp(buf,"data",4));
    MUST(close(check)==0 && close(file)==0 && close(sub)==0 && close(parent)==0);
    MUST(unlink("renamed/sub/dangling")==0 && unlink("renamed/sub/alias")==0);
    MUST(unlink("renamed/sub/file")==0 && rmdir("renamed/sub")==0);
    MUST(unlink("renamed/link")==0 && rmdir("renamed")==0);
    puts("PASS: held directory, real file open, exclusive create, no-follow read/write and truncation, dangling link");
    return 0;
}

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
#ifdef SST_REQUIRE_VFS
    if (sst_vfs_ready() != 0) { perror("SSTvfs"); return 77; }
#endif
    struct stat st, alias, second;
    /* Keep all fixtures, including truncation tests, inside a new directory. */
    if (mkdir("nofollow-check", 0700) || chdir("nofollow-check"))
        return 2;
    if (check_held_parent())
        return 1;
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
