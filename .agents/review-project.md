# Review — projektspezifisch: TriMark

Ergänzt `.agents/review.md`. Bei einem Widerspruch gilt die Rangfolge dort.

## Grundlagen

- Gemeinsames Designdokument: `docs/notes/mvp-reader-architecture.md`; verbindlich
  sind die Abschnitte, die die Tech Spec des Features nennt.
- `docs/notes/backlog/` enthält noch nicht begonnene Features; für den geprüften PR
  nicht bindend, darf ihm aber nicht widersprechen.

## Build und Tests

```sh
cmake -S . -B "$TMPDIR/trimark-review" -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.1/macos \
      -DTRIMARK_WARNINGS_AS_ERRORS=ON -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build "$TMPDIR/trimark-review" -j
ctest --test-dir "$TMPDIR/trimark-review" --output-on-failure
sdd gate pre-merge
```

WebEngine-Tests setzen `QT_QPA_PLATFORM=offscreen` und die Chromium-Flags über
CTest selbst. Statische Analyse: `clazy-standalone -p "$TMPDIR/trimark-review/compile_commands.json"`,
`clang-tidy` falls installiert. Der Python-Linter von `.agents/skills/qt-cpp-review`
ist derzeit nicht im Repository.

## Checkliste

**Architektur und Schichten** (Verfassung, Abschnitt Architektur)
- `src/core` und `src/extensions` verwenden weder Qt Widgets noch WebEngine.
- Targets `trimark_core`, `trimark_extensions`, `trimark_widgets`, `trimark_ui`,
  `trimark_app`, `TriMark`; Abhängigkeiten `app` → `ui` → `widgets` → `core`; jedes
  Target linkt die Qt-Module seiner öffentlichen Header `PUBLIC`, das Executable
  nur `trimark_app`.
- Neue Funktionen über die Erweiterungsschnittstellen (Render-Pipeline,
  Preview-Assets, Commands), nicht über Sonderfälle in `MainWindow` oder
  `MarkdownRenderer`.

**Sicherheit der Vorschau** (Verfassung, Abschnitt Security; ADR 0002, ADR 0003)
- Safe Mode und `tagfilter` bleiben an, keine Inline-Skripte, CSP aus dem
  Designdokument unverändert.
- Lokale Bilder nur aus dem Ordner des Dokuments und seinen Unterordnern:
  `PathGuard` vor jedem Dateisystemzugriff, `ResourcePolicy` (kanonisch,
  komponentenweise, MIME nach Inhalt), im Scheme-Handler erneut gegen das aktuelle
  Dokument; ausgeliefert wird nur der kanonische Pfad.
- Links: extern nur über `QDesktopServices`, lokal nur Markdown innerhalb des
  geöffneten Ordners; nur `NavigationTypeLinkClicked` und neue Fenster gehen an
  `LinkPolicy`, nie Navigation oder neue Fenster in der Web-View.
- Profil off-the-record je Vorschau, gehärtete Einstellungen, Seite vor Profil
  zerstört. `PreviewBridge` sendet nur über schreibgeschützte Properties mit
  `NOTIFY`, nie über reine Signale; kein Inhalt per `runJavaScript`.

**Daten und Threads**
- `QSaveFile`, keine stille Überschreibung, fehlgeschlagenes Laden erzeugt kein
  leeres Dokument; Render- und Lade-Worker ohne `this`, veraltete Ergebnisse
  verworfen.

**Standards**
- C++23, keine Warnungen auf GCC, Clang, Apple Clang und MSVC; SPDX-Kopf
  Apache-2.0 und Doxygen-Dateikopf; Kommentare Englisch; sichtbare Texte mit
  `tr()` (`i18n/trimark_de.ts`, `i18n/trimark_en.ts`).
- Abhängigkeiten: Conan zuerst, FetchContent nur wenn nicht in ConanCenter, je
  Abhängigkeit ein ADR, nur permissive Lizenzen; Drittdateien in
  `resources/licenses/THIRD_PARTY_NOTICES.md`.

## Bekannte, akzeptierte Befunde

- `SDD-025`: sdd erkennt Qt-Test-Funktionen nicht als Testdeklaration
  (sdd_studio#41). Nicht melden.
- `SDD-024` für Dateien, die nur wegen eines veralteten lokalen `main` im Diff
  erscheinen. Gegen `origin/main` prüfen.
