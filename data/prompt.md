# CLAUDE CODE PROMPT

You are a senior C++23 and Qt6 architect with deep experience building professional cross-platform desktop applications for Linux, macOS, and Windows.

Your task is to design and implement a complete production-quality Markdown Reader application.

Do not create a simplified demo or proof-of-concept.

Generate a clean, maintainable, scalable architecture with complete source code, CMake files, project structure, and implementation details.

---

# Project Overview

Create a desktop application named:

Markdown Reader

Purpose:

- Browse Markdown documentation inside a folder/project.
- Edit Markdown source.
- Display a live rendered GitHub-Flavored Markdown preview.
- Support flexible panel layouts.
- Work identically on Linux, macOS, and Windows.

The application should feel similar to a lightweight combination of:

- Obsidian
- MarkText
- Typora
- Visual Studio Code Explorer

while remaining intentionally simple and focused.

---

# Technology Requirements

Language:

- C++23

Framework:

- Qt 6.10 or newer

Package Manager:

- Conan

Build System:

- CMake

UI Framework:

- Qt Widgets

Renderer:

- QWebEngineView

Markdown Parser:

- cmark-gfm

License Compatibility:

- Must only use permissive open-source dependencies
- MIT
- BSD
- Apache-2.0

No GPL dependencies.

---

# Supported Platforms

- Linux
- macOS
- Windows

The codebase must compile cleanly on:

- GCC
- Clang
- Apple Clang
- MSVC

Avoid platform-specific hacks whenever possible.

---

# User Interface Layout

The main window consists of three vertical panels.

Default layout:

+------------------------------------------------------+
| Explorer | Markdown Preview | Markdown Source        |
+------------------------------------------------------+

Panel 1:

Explorer

Contents:

- Folder tree
- Markdown files
- Subdirectories

Implementation:

- QFileSystemModel
- QTreeView

Panel 2:

Preview

Contents:

- Rendered GitHub-Flavored Markdown

Implementation:

- QWebEngineView

Panel 3:

Source

Contents:

- Editable markdown source code

Implementation:

- QPlainTextEdit

---

# Layout Management

The user can dynamically switch layouts.

Supported modes:

## Single Panel Mode

Show only:

- Explorer
or
- Preview
or
- Source

fullscreen within central area.

---

## Two Panel Mode

Any combination:

Explorer + Preview

Explorer + Source

Preview + Source

---

## Three Panel Mode

Default.

---

# Panel Reordering

Panel order must be configurable.

Examples:

Explorer | Preview | Source

Explorer | Source | Preview

Preview | Explorer | Source

Source | Preview | Explorer

Do not hardcode positions.

Implement dynamic panel management.

Suggested approach:

- QSplitter
- Rebuild layout from saved panel order

---

# Toolbar

Provide a compact icon toolbar.

Functions:

- Open Folder
- Explorer only
- Preview only
- Source only
- Two Panel Mode
- Three Panel Mode
- Swap Layout
- Reload
- Settings

Use:

QIcon::fromTheme()

with fallback icons.

No external icon packs.

---

# Application Menu

Provide standard menu structure.

File

- Open Folder
- Reload
- Exit

View

- Single Panel
- Two Panel
- Three Panel
- Reset Layout

Settings

- Preferences

Help

- About

---

# Markdown Rendering

Requirements:

GitHub-Flavored Markdown.

Support:

- headings
- emphasis
- code blocks
- fenced code blocks
- tables
- task lists
- block quotes
- links
- images
- horizontal rules
- nested lists
- strikethrough

Use:

cmark-gfm

Convert:

Markdown → HTML

Then render inside:

QWebEngineView

---

# Styling

Use GitHub-style rendering.

Support:

- Light Theme
- Dark Theme

Automatically follow system theme.

Provide CSS assets for both themes.

Switch dynamically.

---

# Live Preview

Editing the markdown source must update preview automatically.

Requirements:

- Debounced updates
- 300-500 ms delay
- No rendering on every keystroke

Workflow:

User edits markdown

↓

Debounce timer

↓

Render HTML

↓

Update QWebEngineView

---

# File Handling

Opening a folder populates:

QFileSystemModel

Selecting a Markdown file:

- load file
- render preview
- update editor

Supported extensions:

- .md
- .markdown
- .mdown

---

# Drag & Drop

Support:

Drag markdown file

↓

Drop into application

↓

Open file

---

# Auto Save

When source content changes:

- start timer

After inactivity:

- save automatically

No save dialog required.

---

# Image Support

Markdown images must work.

Support:

- relative paths
- absolute paths
- local filesystem images

Examples:

images/logo.png

../docs/image.png

Ensure correct path resolution.

---

# Settings Persistence

Use:

QSettings

Persist:

- window geometry
- maximized state
- splitter sizes
- panel order
- layout mode
- last opened directory
- theme preference

Automatically restore on startup.

---

# Architecture

Use a modular architecture.

Generate complete implementation for:

MarkdownReader

src/
│
├── app/
│   └── Application.cpp
│
├── core/
│   ├── DocumentManager.h
│   ├── DocumentManager.cpp
│   ├── MarkdownRenderer.h
│   ├── MarkdownRenderer.cpp
│   ├── SettingsManager.h
│   └── SettingsManager.cpp
│
├── models/
│   ├── ExplorerModel.h
│   └── ExplorerModel.cpp
│
├── widgets/
│   ├── ExplorerWidget.h
│   ├── ExplorerWidget.cpp
│   ├── PreviewWidget.h
│   ├── PreviewWidget.cpp
│   ├── SourceEditorWidget.h
│   └── SourceEditorWidget.cpp
│
├── ui/
│   ├── MainWindow.h
│   └── MainWindow.cpp
│
└── main.cpp

---

# Class Responsibilities

DocumentManager

Responsible for:

- loading files
- saving files
- tracking current file

MarkdownRenderer

Responsible for:

- markdown parsing
- HTML generation
- theme CSS injection

SettingsManager

Responsible for:

- reading settings
- writing settings

ExplorerWidget

Responsible for:

- project tree
- file selection

PreviewWidget

Responsible for:

- QWebEngineView
- displaying generated HTML

SourceEditorWidget

Responsible for:

- source editing
- change notifications

MainWindow

Responsible for:

- layout management
- toolbars
- menus
- panel switching
- panel ordering

---

# Performance Requirements

Handle folders containing:

- thousands of markdown files

Open documents:

- up to several megabytes

Preview updates must remain responsive.

Avoid unnecessary full UI rebuilds.

---

# Code Quality Requirements

Use:

- modern C++23
- RAII
- smart pointers
- const correctness
- noexcept where appropriate
- strong typing
- enum class
- std::filesystem where useful

Avoid:

- global state
- singletons
- macros
- QObject abuse
- god classes

---

# CMake Requirements

Generate:

- root CMakeLists.txt
- src/CMakeLists.txt if necessary

Detect:

- Qt6
- Qt6::Widgets
- Qt6::WebEngineWidgets

Integrate:

- cmark-gfm

Provide clean dependency structure.

---

# Deliverables

Generate:

1. Complete architecture description
2. Component diagram
3. Class diagram (Mermaid)
4. Full project tree
5. Root CMakeLists.txt
6. All headers
7. All source files
8. Theme CSS files
9. Build instructions
10. Platform notes
11. Future extension points

Output complete code.

Do not omit implementations.

Do not use placeholders like:

// TODO

or

Implementation left out.

Provide complete compilable source code.