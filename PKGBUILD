# Maintainer: d4ruerk <https://github.com/d4ruerk/PandaManager>
# SPDX-License-Identifier: GPL-3.0-or-later

pkgname=pandamanager
pkgver=1.0.0
pkgrel=1
pkgdesc="File manager Next-Gen Dual-Pane & Hybrid per KDE Plasma 6 (CachyOS)"
arch=('x86_64' 'aarch64')
url="https://github.com/d4ruerk/PandaManager"
license=('GPL-3.0-or-later')
depends=(
    'qt6-base'
    'qt6-multimedia'
)
makedepends=(
    'cmake'
    'ninja'
    'clang'
    'qt6-tools'
)
optdepends=(
    'kwindowsystem: effetto sfocatura nativa Liquid Glass su Plasma / Wayland / X11'
)
source=("${pkgname}-${pkgver}.tar.gz::${url}/archive/refs/tags/v${pkgver}.tar.gz")
sha256sums=('SKIP')  # sostituire con il checksum reale del tarball firmato

# ── Verificare firma GPG del tarball ─────────────────────────────────────────
# validpgpkeys=('FINGERPRINT_SVILUPPATORE')

prepare() {
    cd "${pkgname}-${pkgver}"
}

build() {
    cmake \
        -B build \
        -S "${pkgname}-${pkgver}" \
        -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr \
        -DENABLE_SANITIZERS=OFF \
        -Wno-dev
    cmake --build build -j"$(nproc)"
}

check() {
    QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
}

package() {
    DESTDIR="${pkgdir}" cmake --install build

    # Licenza
    install -Dm644 "${pkgname}-${pkgver}/LICENSE" \
        "${pkgdir}/usr/share/licenses/${pkgname}/LICENSE"

    # Documentazione
    for doc in README.md CHANGELOG.md SECURITY.md PRIVACY.md ACCESSIBILITY.md; do
        [[ -f "${pkgname}-${pkgver}/${doc}" ]] && \
            install -Dm644 "${pkgname}-${pkgver}/${doc}" \
                "${pkgdir}/usr/share/doc/${pkgname}/${doc}"
    done

    # AppStream metainfo
    install -Dm644 \
        "${pkgname}-${pkgver}/assets/org.cachyos.PandaManager.appdata.xml" \
        "${pkgdir}/usr/share/metainfo/org.cachyos.PandaManager.appdata.xml"

    # Icona
    install -Dm644 \
        "${pkgname}-${pkgver}/assets/panda_icon.png" \
        "${pkgdir}/usr/share/icons/hicolor/256x256/apps/org.cachyos.PandaManager.png"
}
