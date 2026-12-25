/**
 * SPDX-License-Identifier: Apache-2.0
 * @file IconProvider.hpp
 * @brief Bundled SVG icons rendered with the current palette.
 */
#pragma once

#include <QIcon>
#include <QString>

#include <optional>

namespace trimark::ui {

/** @brief Icon identifiers used by the menus and the toolbar. */
enum class IconId {
    NewFile,
    OpenFolder,
    ExplorerOnly,
    PreviewOnly,
    SourceOnly,
    TwoPanel,
    ThreePanel,
    Swap,
    ToggleExplorer,
    FullWidth,
    Reload,
    Settings,
};

/**
 * @brief Provides QIcons backed by an engine that renders bundled SVGs.
 *
 * The SVG sources use `currentColor`; the engine substitutes the palette colour
 * of the requested mode at paint time and renders at the requested device pixel
 * ratio (docs/notes/mvp-reader-architecture.md, "Schnittstellen"). Icons
 * therefore follow a light or dark theme without being re-assigned.
 */
class IconProvider {
public:
    [[nodiscard]] static QIcon icon(IconId id);
    /**
     * @brief QIcon of the application itself (feature app-icon).
     *
     * Holds every committed PNG size (16, 32, 48, 64, 128, 256 and 512 px) from
     * `:/app-icon/`, so title bars, task bars and the Dock pick a suited size.
     * The application sets it as the window icon at start-up.
     */
    [[nodiscard]] static QIcon applicationIcon();
    /** @brief Resource name of @p id, e.g. `reload`. */
    [[nodiscard]] static QString iconName(IconId id);
    /** @brief Icon for an extension command's `iconName`; empty if unknown. */
    [[nodiscard]] static std::optional<IconId> iconIdFromName(const QString& name);
};

} // namespace trimark::ui
