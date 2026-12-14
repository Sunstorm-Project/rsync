# rsync 3.4.1 testing

The SVR4 package installed with pkgadd on Solaris 7 SPARC in QEMU and passed pkgchk. Copied a directory locally and compared the source and destination file byte for byte.

## 3.5.2 release qualification

The Solaris 7 SDK lacks atomic no-follow opens. This affects ordinary sender reads as well as confined directory traversal and receiver writes. The development recipe rejects unsupported headers before staging. The existing libsolcompat directory-relative functions cannot guarantee an atomic final-component check. No 3.5.2 Solaris package is qualified.

With a suitable target implementation, run the compiled rsync-check-nofollow in a new private directory on the target. It requires successful regular-file and directory opens, rejection of final symlinks by open and openat, and an unchanged regular file after a refused truncation. A passing probe requires further review of the atomicity guarantee and the upstream confinement tests. An absent implementation, a header-only flag, or an unconditional rejection of all opens is insufficient.

After installing the actual SVR4 package, run recipes/rsync/test.sh on the target. It exercises recursive synchronization, timestamps, permissions, symlink preservation, updates and deletion. Also run the upstream links, delete, chmod, relative, secure-relpath-validation and symlink-ignore cases on the supported build.

The older sysroot overlay defined O_NOFOLLOW in fcntl.h even though the Solaris 7 sys/fcntl.h interface did not provide the flag. That combination could compile the sender. The build preflight rejects it too. An SS4 guest did accept O_CREAT with O_EXCL for a newly created name relative to a held directory, rejecting preexisting files and both kinds of symbolic links on the tested filesystem. That narrow capability cannot safely open an existing file.

Run the target probe in a fresh private directory for each file-offset ABI. It must keep a directory descriptor usable across a rename, accept ordinary reads and exclusive creation, and reject nonexclusive creation through a dangling symlink without creating the target. It checks file contents and identity after refusing writable opens and requires linkat with flags zero to hard-link the symlink itself. Exit 77 from a diagnostic build means unsupported and blocks release. These functional tests cannot prove atomicity. Require an independently reviewed provider before shipping.
