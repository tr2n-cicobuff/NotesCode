# NotesCode

An offline-first notes and code editor written in C++17 with Qt 6 Widgets.
Notes live in a plain folder (a "vault") of Markdown and text files, so they work with any other tool and with Git.

> Work in progress. Desktop first, Android support is in progress.
>
> This is a personal learning project. It is not intended for commercial use.

## Features

- Vault with a file tree: create, rename, delete (to a `.trash` folder), import files and folders (button or drag and drop)
- Tabbed editor with autosave, line numbers, auto-indent and Markdown highlighting
- Run code: Python, C, C++ and Java, on the desktop directly or on Android through Termux; output panel with input, stop button, build errors in red
- Two panes side by side: move tabs between them, one file open in one place only
- Code editing: syntax highlighting for C/C++, Python and Java, block indent (Tab / Shift+Tab), comment toggle, find and replace
- Safe saving: atomic writes, UTF-8 only, BOM and CRLF preserved so Git diffs stay clean
- Non-text files open with the system's default app instead of being damaged
- Tasks: turn selected text into a `- [ ]` item in `tasks.md` with a link back to the note, toggle checkboxes with one shortcut
- Sync with a GitHub repository without installing Git: Pull and Push buttons, one commit per Push, a conflicting file keeps your version and saves GitHub's next to it
- Open tabs are remembered between launches
- Files changed outside the app (another program, Pull) are reloaded in open tabs, with a prompt if you have unsaved edits
- Light and dark themes

## Shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+O | Open vault |
| Ctrl+N | New file |
| Ctrl+Shift+N | New folder |
| Ctrl+I | Import files |
| Ctrl+T | Make task from selection |
| Ctrl+Enter | Toggle task done |
| Ctrl+Shift+T | Open `tasks.md` |
| Tab / Shift+Tab | Indent / unindent selected lines |
| Ctrl+/ | Toggle line comment |
| Ctrl+F / Ctrl+H | Find / replace |
| F3 / Shift+F3 | Next / previous match |
| Ctrl+\\ | Split editor into two panes |
| Ctrl+Alt+Left / Right | Move tab to the other pane |
| Ctrl+F5 / Shift+F5 | Run / stop the current file |
| F2 / Del | Rename / delete in the file tree |

## GitHub sync

Open **Sync > GitHub settings**, enter the repository (`owner/name`), an optional branch and a token, and press **Test connection**.
Create a fine-grained personal access token for that one repository with **Contents: Read and write**.
The token is stored in the app's settings file on your computer in plain text.

Pull downloads what changed on GitHub; Push sends what changed locally as a single commit.
If a file changed on both sides, Push skips it and asks you to run Pull first; Pull keeps your file and saves
the GitHub version as `name (conflict from GitHub).ext` so you can compare them.
Not synced: `.git`, `.trash`, `.sync`, `.obsidian`, `node_modules`, `__pycache__` and files over 5 MB.

## Android

> **Status:** the Android build and the Termux runner are experimental. The logic was tested on a computer (phone layout
> preview and a real helper script), but not yet on a physical device.

The same code builds for Android (Qt 6 for Android, CMake). On a phone the interface switches to one column:
a file list (button **Files**) and the editor, a row of code keys (Tab, brackets, undo) above the keyboard,
and a notes folder inside the app that you sync with **Pull** and **Push**. Code runs in Termux: the app sends the file to a small helper script (`termux/notescode-runner.py`)
listening on localhost, protected by a random token, and shows its output.
To preview the phone layout on a computer, start the app with the environment variable `NOTESCODE_PHONE=1`.

## Build

Requirements: a C++17 compiler, CMake 3.21+ and Qt 6 (Widgets and Network).

```
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/your_kit
cmake --build build
```

Or open `CMakeLists.txt` in Qt Creator and press Run.

## Project layout

```
src/
  main.cpp
  app/      main window, settings, themes, platform checks
  vault/    vault file operations, file tree
  editor/   text editor, tabs, syntax highlighting, extra keys for the phone
  run/      run plan, local and Termux runners, output panel
  sync/     GitHub sync: comparison logic, API client, Pull and Push engine, settings dialog
  tasks/    task list logic
```

## Roadmap

- Test on a real phone and fix what turns up
- Keep the GitHub token in the Android Keystore
- Update `[[links]]` when a note is renamed

## License

Licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE): you may use, study and modify the code
for personal and other noncommercial purposes. Commercial use is not permitted.
This is a source-available license, not an OSI-approved open source license.

The project uses Qt, which has its own license terms (see [qt.io/licensing](https://www.qt.io/licensing)).
