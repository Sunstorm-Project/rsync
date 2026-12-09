PKG_CODE="SSTrsync"
VERSION="3.4.1"
URL="https://download.samba.org/pub/rsync/src/rsync-3.4.1.tar.gz"
SHA256="2924bcb3a1ed8b551fc101f740b9f0fe0a202b115027647cf69850d65fd88c52"

build_rsync() {
    banner "Building: rsync ${VERSION}"
    local dest="${STAGING}/rsync"
    rm -rf "$dest" "${WORK}/rsync-${VERSION}"

    ensure_deps rsync

    download "${URL}" "${SOURCES}/rsync-${VERSION}.tar.gz"
    verify_sha256 "${SOURCES}/rsync-${VERSION}.tar.gz" "${SHA256}"
    cd "$WORK" && tar xf "${SOURCES}/rsync-${VERSION}.tar.gz"

    # rsync.h defines `strdup(s)` to `my_strdup(s, __FILE__, __LINE__)` and
    # the `my_strdup` body lives `static inline` in ifuncs.h.  lib/getaddrinfo.c
    # includes rsync.h but not ifuncs.h, so when gcc 15.2 declines to inline
    # `my_strdup`, the linker can't find it (`undefined reference`).  Add the
    # ifuncs.h include after the rsync.h include so the inline body is visible.
    local rsync_getaddr="${WORK}/rsync-${VERSION}/lib/getaddrinfo.c"
    if [ -f "${rsync_getaddr}" ] && ! grep -q '#include "../ifuncs.h"' "${rsync_getaddr}"; then
        sed -i 's|^#include "rsync.h"$|#include "rsync.h"\n#include "../ifuncs.h"|' "${rsync_getaddr}"
    fi

    # Solaris 7 lacks O_XATTR / attropen / extended attributes.
    # rsync's configure uses --disable-xattr-support / --disable-acl-support
    # (NOT --disable-xattr, which is silently ignored).  Without these,
    # host_os=solaris* triggers HAVE_SOLARIS_XATTRS and lib/sysxattrs.c
    # references O_XATTR (Solaris 10+ only).
    std_cross_build rsync "${WORK}/rsync-${VERSION}" "$dest" \
        --disable-xxhash \
        --disable-zstd \
        --disable-lz4 \
        --disable-xattr-support \
        --disable-acl-support \
        --with-included-popt

    pkg_staging "${PKG_CODE}" "${VERSION}" "${dest}" "${PACKAGES_DIR}/rsync"
}
