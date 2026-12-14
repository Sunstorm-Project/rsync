PKG_CODE="SSTrsync"
VERSION="3.5.2"
URL="https://download.samba.org/pub/rsync/src/rsync-3.5.2.tar.gz"
SHA256="a10d591825251e070f74c98df3daad195def4ed81b4a2de16169026aea33f6c8"

build_rsync() {
    banner "Building: rsync ${VERSION}"
    local dest="${STAGING}/rsync"
    rm -rf "$dest" "${WORK}/rsync-${VERSION}"

    ensure_deps rsync || return 1

    # The old-system fallback in secure_relative_open is a plain open.
    # Reject insufficient target headers before attempting any packaging.
    # The resulting probe must also pass on the target before promotion.
    "${CC}" -DSST_REQUIRE_VFS -D_FILE_OFFSET_BITS=64 ${COMMON_CPPFLAGS} ${COMMON_CFLAGS} ${COMMON_LDFLAGS} \
        "${PACKAGES_DIR}/rsync/check-nofollow.c" ${COMMON_LIBS} \
        -o "${WORK}/rsync-check-nofollow" || return 1

    download "${URL}" "${SOURCES}/rsync-${VERSION}.tar.gz"
    verify_sha256 "${SOURCES}/rsync-${VERSION}.tar.gz" "${SHA256}"
    cd "$WORK" && tar xf "${SOURCES}/rsync-${VERSION}.tar.gz"

    patch -d "${WORK}/rsync-${VERSION}" -p1 <"${PACKAGES_DIR}/rsync/sstvfs.patch" || return 1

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
    # Solaris 7 has no libidn2. Keep the 3.4.1 hostname feature set.
    std_cross_build rsync "${WORK}/rsync-${VERSION}" "$dest" \
        --disable-idn \
        --disable-xxhash \
        --disable-zstd \
        --disable-lz4 \
        --disable-xattr-support \
        --disable-acl-support \
        --with-included-popt || return 1

    pkg_staging "${PKG_CODE}" "${VERSION}" "${dest}" "${PACKAGES_DIR}/rsync"
}
