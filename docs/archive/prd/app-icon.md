---
feature: app-icon
status: archived
archive-after:
touches:
  - resources/app-icon/**
  - tools/**
  - src/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - docs/arc42.md
  - docs/architecture/**
release: 0.4.0
---

# PRD — Application icon (`app-icon`)

## Problem

TriMark has no application icon: the Dock, the task bar, the window and the app bundle show the platform's generic placeholder, so TriMark is hard to find among open windows. Found by the owner when testing `main` on 2026-12-11.

## Ziel

TriMark shows its own icon wherever the platform shows an application icon. The owner chose the design on 2026-12-11: a dark rounded square with the three panels (Explorer, Preview, Source) and a blue "MD" badge, without an arrow.

## Nutzer

- Everyone who runs TriMark on Linux, macOS or Windows.

## Umfang

- One SVG master of the chosen design in the repository.
- The macOS bundle icon, the Windows executable icon and the window icon on all platforms, generated from the master.

## Nicht-Ziele

- Installers, Linux `.desktop` files, file-type associations or document icons (no packaging yet).
- A separate dark/light or tinted icon variant.

## Akzeptanzkriterien

- **AC-1** The repository contains the SVG master of the chosen design (dark rounded square, three panels, blue badge with the letters "MD", no arrow) with an SPDX header, and a script that regenerates every derived icon file from it. The derived files are committed, so a normal build needs no extra tool.
- **AC-2** On macOS the app bundle carries the icon (`CFBundleIconFile` in `Info.plist`, the `.icns` in `Contents/Resources`), so Finder and the Dock show it.
- **AC-3** On Windows the executable embeds the icon (`.ico` with at least 16, 32, 48 and 256 px) through a resource file.
- **AC-4** On every platform the application window icon is set from the embedded icon in sizes from 16 to 512 px, so title bars, task bars and the About dialog can use it.
