#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# Baut TriMark als AppImage (Linux x86_64) mit linuxdeploy + linuxdeploy-plugin-qt.
#
#   packaging/linux/build_appimage.sh   (from any working directory)
#
# Ergebnis: TriMark-<version>-x86_64.AppImage im Wurzelverzeichnis des Repos.
#
# Qt kommt aus dem Qt-Installer (nie über Conan, ADR 0002). Pfad über QT_ROOT
# überschreibbar, z. B.:  QT_ROOT=~/Qt/6.12.1/gcc_64 packaging/linux/build_appimage.sh
set -euo pipefail

# --- 1. Konfiguration ---
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# packaging/linux/ -> Wurzel des Repos; alle Pfade unten sind relativ dazu.
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
cd "$REPO_ROOT"

QT_ROOT="${QT_ROOT:-$HOME/Qt/6.12.0/gcc_64}"
if [ ! -x "$QT_ROOT/bin/qmake" ]; then
    echo "Fehler: kein Qt unter '$QT_ROOT' gefunden (QT_ROOT setzen)." >&2
    exit 1
fi
export QMAKE="$QT_ROOT/bin/qmake"   # wird von linuxdeploy-plugin-qt benötigt
export LD_LIBRARY_PATH="$QT_ROOT/lib:${LD_LIBRARY_PATH:-}"

APP_NAME=TriMark                  # CMake-Target / Binary-Name
APP_ID=trimark                    # Name von .desktop und Icon
BUILD_DIR=build_appimage
APP_DIR=AppDir
ICON_SRC=resources/app-icon

# Version aus CMakeLists.txt (project(... VERSION x.y.z ...)) — linuxdeploy nutzt $VERSION im Dateinamen
VERSION="$(sed -n '/^project(/,/)/s/.*VERSION[[:space:]]\+\([0-9.]\+\).*/\1/p' CMakeLists.txt | head -n1)"
export VERSION

# Aufräumen
rm -rf "$APP_DIR" "${APP_NAME}"-*.AppImage

# --- 2. Tools herunterladen (linuxdeploy) ---
for tool in linuxdeploy linuxdeploy-plugin-qt; do
    if [ ! -f "${tool}-x86_64.AppImage" ]; then
        echo "Downloading ${tool}..."
        wget -nc "https://github.com/linuxdeploy/${tool}/releases/download/continuous/${tool}-x86_64.AppImage"
        chmod +x "${tool}-x86_64.AppImage"
    fi
done

# --- 3. Bauen & Installieren (in AppDir) ---
echo "Building ${APP_NAME} ${VERSION}..."

# CMAKE_INSTALL_PREFIX=/usr: AppImages erwarten die Binary unter usr/bin.
cmake -S . -B "$BUILD_DIR" \
    -DCMAKE_PREFIX_PATH="$QT_ROOT" \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=OFF

cmake --build "$BUILD_DIR" -j"$(nproc)"

# Installation in das AppDir (simuliert das Root-Dateisystem)
DESTDIR="$REPO_ROOT/$APP_DIR" cmake --install "$BUILD_DIR"

# --- 4. Icons und Desktop-Datei ins AppDir ---
echo "Deploying icons and desktop file..."

for size in 16 32 48 64 128 256 512; do
    dir="$APP_DIR/usr/share/icons/hicolor/${size}x${size}/apps"
    mkdir -p "$dir"
    cp "$ICON_SRC/${APP_ID}-${size}.png" "$dir/${APP_ID}.png"
done
mkdir -p "$APP_DIR/usr/share/icons/hicolor/scalable/apps"
cp "$ICON_SRC/${APP_ID}.svg" "$APP_DIR/usr/share/icons/hicolor/scalable/apps/${APP_ID}.svg"

mkdir -p "$APP_DIR/usr/share/applications"
cp "$SCRIPT_DIR/${APP_ID}.desktop" "$APP_DIR/usr/share/applications/"

# --- 5. AppImage erstellen ---
echo "Generating AppImage..."

# Qt-Plugin: Styles, IconEngines, PlatformThemes und WebEngine explizit anfordern
export EXTRA_QT_PLUGINS="webengine,svg,styles,iconengines,platformthemes,platforms"
export LINUXDEPLOY_EXCLUDED_LIBRARIES="libqsqlodbc.so;libqsqlmysql.so;libqsqlpsql.so;libqsqlibase.so;libqsqlmimer.so;libqsqloci.so"
# Wayland-Plattform mitliefern (sonst nur xcb → XWayland). Das Qt-Plugin zieht
# dabei auch wayland-shell-integration, -decoration-client usw. nach.
export EXTRA_PLATFORM_PLUGINS="libqwayland.so"

# Die EGL-Integration für Wayland nimmt das Qt-Plugin nicht mit; ohne sie
# fehlt OpenGL ("Failed to load client buffer integration: wayland-egl").
WL_GFX_DIR="$APP_DIR/usr/plugins/wayland-graphics-integration-client"
mkdir -p "$WL_GFX_DIR"
cp "$QT_ROOT/plugins/wayland-graphics-integration-client/libqt-plugin-wayland-egl.so" "$WL_GFX_DIR/"

# AppRun-Hook: unter Wayland nativ starten; nur unter X11/XWayland die
# GPU-Komposition von QtWebEngine abschalten (sonst Abbruch "Failed to create
# GBM buffer for GLX"). Vom Benutzer gesetzte Werte haben Vorrang.
mkdir -p "$APP_DIR/apprun-hooks"
cat > "$APP_DIR/apprun-hooks/trimark-platform.sh" <<'HOOK'
if [ -z "${QT_QPA_PLATFORM:-}" ] && [ -n "${WAYLAND_DISPLAY:-}" ]; then
    export QT_QPA_PLATFORM="wayland;xcb"
fi
case "${QT_QPA_PLATFORM:-xcb}" in
    wayland*) ;;
    *) export QTWEBENGINE_CHROMIUM_FLAGS="${QTWEBENGINE_CHROMIUM_FLAGS:---disable-gpu-compositing}" ;;
esac
HOOK

./linuxdeploy-x86_64.AppImage \
    --appdir "$APP_DIR" \
    --executable "$APP_DIR/usr/bin/${APP_NAME}" \
    --deploy-deps-only "$WL_GFX_DIR" \
    --desktop-file "$APP_DIR/usr/share/applications/${APP_ID}.desktop" \
    --icon-file "$ICON_SRC/${APP_ID}-256.png" \
    --icon-filename "${APP_ID}" \
    --plugin qt \
    --output appimage

echo "Fertig: $(ls "${APP_NAME}"-*.AppImage 2>/dev/null || echo 'AppImage im aktuellen Ordner')"
