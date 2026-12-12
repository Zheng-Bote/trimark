workspace "TriMark" "C4 system context of the TriMark Markdown reader and editor." {

    !identifiers hierarchical

    model {
        user = person "Writer / reader" "Desktop user who reads and edits Markdown documentation."

        trimark = softwareSystem "TriMark" "Cross-platform C++23 / Qt 6 desktop app: Explorer | Preview | Source, GitHub-Flavored Markdown preview, atomic saving." {
            tags "InScope"
        }

        files = softwareSystem "Local file system" "Markdown folders, .md files and the images next to them." {
            tags "Data"
        }
        settings = softwareSystem "Platform settings store" "QSettings backend: plist (macOS), registry (Windows), INI (Linux)." {
            tags "Data"
        }
        browser = softwareSystem "System web browser" "Opens external links handed over by TriMark." {
            tags "External"
        }
        os = softwareSystem "Operating system" "Colour scheme, locale and file-change notifications." {
            tags "External"
        }
        github = softwareSystem "GitHub REST API" "Release metadata of TriMark." {
            tags "External"
        }
        web = softwareSystem "Remote web resources" "Never loaded by the preview." {
            tags "Blocked"
        }

        user -> trimark "Opens folders, reads, edits, creates, trashes, drops files" "Qt Widgets GUI"
        trimark -> files "Reads, creates, saves atomically, watches, moves to trash" "QFile, QSaveFile, QFileSystemWatcher"
        trimark -> settings "Stores layout, theme, session, preferences" "QSettings"
        trimark -> browser "Hands over external links" "QDesktopServices"
        os -> trimark "Notifies theme, locale and file changes" "Qt platform integration"
        trimark -> github "Asks for the latest release (optional HTTPS GET, at most once a day)" "HTTPS/JSON"
        trimark -> web "Never loads (blocked by CSP and link policy)" "none"
    }

    views {
        systemContext trimark "SystemContext" "System Context – TriMark" {
            include *
            autolayout tb
        }

        styles {
            element "Element" {
                color "#1A202C"
                stroke "#2B6CB0"
                strokeWidth 2
            }
            element "Person" {
                shape Person
                background "#E8F1FB"
            }
            element "InScope" {
                background "#E8F1FB"
            }
            element "External" {
                background "#F2F2F2"
                stroke "#6B7280"
                border dashed
            }
            element "Data" {
                shape Cylinder
                background "#FFF7E6"
                stroke "#B7791F"
            }
            element "Blocked" {
                background "#FDF2F2"
                stroke "#C53030"
                color "#742A2A"
                border dashed
            }
            relationship "Relationship" {
                color "#2B6CB0"
            }
        }
    }
}
