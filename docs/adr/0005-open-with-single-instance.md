---
status: proposed
date: 2026-12-12
supersedes: []
references: [docs/adr/0002-tech-stack.md, docs/prd/open-with.md, docs/design/open-with.md, constitution.md]
---

# ADR 0005 — "Open with TriMark": file associations and a single running instance

## Kontext

The owner asked on 2026-12-12 that Markdown files can be opened with TriMark from the file manager: Finder (macOS), Dolphin (Linux) and Explorer (Windows). Today TriMark ignores its command-line arguments, does not handle the macOS open-document event, declares no document types in its `Info.plist` and no MIME types in `trimark.desktop`. The owner decided:

1. A file opened while TriMark runs goes to the running window, not to a second process.
2. TriMark only registers itself as a candidate ("Open with"); it does not take over the default application.
3. The Windows registration belongs in the installer script, which is added to the repository later.

On macOS, LaunchServices already delivers documents to the running app as `QFileOpenEvent`. On Linux and Windows the file manager starts a new process with the path as argument; forwarding it to a running process needs inter-process communication, which TriMark does not have. ADR 0002 lists the Qt modules TriMark may use; `Network` is not among them.

## Entscheidung

1. **Entry points.** TriMark accepts Markdown file paths as positional command-line arguments (`TriMark <file>…`) and handles `QFileOpenEvent` on every platform. Both lead to the existing "open a file from outside" path of the main window (the one used by drag and drop): suffix check, saving pending edits before the switch (with the existing save-failure dialog), and the file's folder becomes the root when the file lies outside the current root.
2. **Single instance on Linux and Windows through `QLocalServer`/`QLocalSocket` (Qt Network).** `Qt6::Network` is added to the Qt modules of ADR 0002, linked only by the composition root (`trimark_app`). At start-up TriMark tries to connect to a per-user server name; if a server answers, it sends its request and exits with code 0; otherwise it starts normally and listens. The server name is derived from the application id and the user (hashed), the socket is created with `QLocalServer::UserAccessOption`, and a stale socket left by a crash is removed before listening.
3. **Protocol.** One message per connection: a magic line `trimark-open/1`, then zero or more absolute file paths, UTF-8, each line ending with a newline; the sender closes the connection. A message that does not end with a newline was cut short and is dropped. A message is at most 64 KiB; longer or malformed messages are dropped. The receiver treats every path as untrusted input and applies the same checks as a dropped file (absolute, existing regular file, Markdown suffix, `PathGuard` lexical rejection). An empty list only raises and activates the window.
4. **Registration, "Open with" only.** macOS: a TriMark `Info.plist` template declares `CFBundleDocumentTypes` for `net.daringfireball.markdown` with role `Editor` and `LSHandlerRank` `Alternate`, plus an imported type declaration for the extensions `md`, `markdown` and `mdown`. Linux: `trimark.desktop` gets `MimeType=text/markdown;text/x-markdown;` and `Exec=TriMark %F`. Windows: the installer adds `OpenWithProgids` / `Applications\TriMark.exe\SupportedTypes` entries and never changes the default association (follow-up, with the installer script). No platform API is called at run time to change file associations.

## Konsequenzen

Positive:

- Opening a Markdown file from the file manager works the same on all three platforms and never loses unsaved edits of the running instance (they are saved before the switch, as in the Explorer).
- The IPC is local to the user's session, carries only paths and is validated like a drop; no network sockets are opened.
- The macOS behaviour needs no IPC at all; the same code path serves the command line, the open-document event and the local socket.

Negative:

- One more Qt module (`Network`, LGPLv3 like the rest of Qt) is deployed with TriMark; `windeployqt`, `macdeployqt` and the AppImage pick it up automatically.
- Two processes started at the same moment can both become the server; the second `listen` then fails and that process runs as a second instance. Accepted: rare and harmless.
- Until the Windows installer script exists, Windows users reach TriMark through "Open with → Choose another app", which already works with the command-line argument.

Constitution rules: no rule text changes. Responsiveness (the socket is asynchronous on the GUI thread, no blocking waits in the running instance; the short connect attempt at start-up happens before the window exists), security (paths from the socket are untrusted input) and "no data loss" (save before switch, save-failure dialog) apply.
