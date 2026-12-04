# wxDEdit

**English** | [正體中文](README.zh-TW.md)

wxDEdit is a cross-platform text/hex editor written in C++ and wxWidgets. It is a fork of [wxMEdit](https://wxmedit.github.io/) 3.2, which is an improved version of [MadEdit](https://sourceforge.net/projects/madedit/).

wxDEdit keeps every feature of wxMEdit (bookmarks, syntax highlighting, word wrap, a wide range of encodings, column mode, hex mode and more) and adds code folding, word auto-completion and highlighting of all search matches.

- Homepage: <https://github.com/denir-li/wxDEdit>
- Current version: **1.0**

## Contents

- [What's new in wxDEdit 1.0](#whats-new-in-wxdedit-10)
- [Keyboard shortcuts](#keyboard-shortcuts)
- [Portable builds](#portable-builds)
- [Building from source](#building-from-source)
- [Syntax files, locale files and settings](#syntax-files-locale-files-and-settings)
- [Version history](#version-history)
- [License](#license)
- [Authors](#authors)
- [Links](#links)

## What's new in wxDEdit 1.0

1. **Code folding** for C/C++, Java, Shell, DOS Batch, UEFI Shell (`.nsh`), Tera Term macro (`.ttl`) and Procomm Plus ASPECT (`.was`). Fold rules live in the syntax files (see below), so other languages can be added without changing the program.
2. **Word auto-completion** using the words of the current file and the keywords of its syntax. The list pops up after 3 characters are typed.
3. **Highlight all matches** of the text being searched (like gedit).
4. **New syntax files**: Markdown, JSON, UEFI Shell Script, Tera Term macro and Procomm Plus ASPECT.
5. **New name and icon**. Settings are stored in `~/.wxdedit/` (Linux) or `%APPDATA%\wxdedit\` (Windows), separately from wxMEdit.
6. **Fixes**
   - wxWidgets 3.x assertions in Find in Files, when saving highlighting schemes (e.g. "Dark") and in Insert Ordered Sequence.
   - A crash in encoding detection on short or binary input (from [IanusInferus/wxMEdit](https://github.com/IanusInferus/wxMEdit)).
   - Wrong font sizes in the editor and too-small toolbar icons on High DPI displays under Windows (from [IanusInferus/wxMEdit](https://github.com/IanusInferus/wxMEdit)).
   - The file `portable_test` was left in the program folder under Windows.
7. **Portable builds**: `build-static.sh` builds a Linux binary that does not depend on the distribution's libicu, and `build-windows.sh` cross-compiles a portable Windows build on Linux.
8. The Traditional Chinese translation is complete and uses 正體中文 and Taiwan usage.

### Folding rules in syntax files

| Key | Meaning |
| --- | --- |
| `FoldBraces` | Bracket pairs that open and close a block, e.g. `{}` |
| `FoldOpen` / `FoldClose` | Words that open and close a block, e.g. `if` … `fi` |
| `FoldMiddle` | Words that split a block, e.g. `else` |
| `FoldFirstWordOnly=Yes` | Fold words count only as the first word of a line |
| `FoldStatementStart=Yes` | Fold words count only at the start of a statement (e.g. after `;`, `&&`, `\|`) |
| `FoldComment=Yes` | Multi-line block comments can be folded |

## Keyboard shortcuts

Shortcuts added in wxDEdit:

| Shortcut | Action |
| --- | --- |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>C</kbd> | Toggle the fold at the caret (View menu) |
| <kbd>Alt</kbd>+<kbd>0</kbd> | Fold all (View menu) |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>0</kbd> | Unfold all (View menu) |
| <kbd>Ctrl</kbd>+<kbd>Enter</kbd> | Complete word (Edit menu) |
| <kbd>Ctrl</kbd>+<kbd>Space</kbd> | Complete word (may be taken by the input method) |

In the completion list, use <kbd>↑</kbd> <kbd>↓</kbd> <kbd>PgUp</kbd> <kbd>PgDn</kbd> to select, <kbd>Enter</kbd> or <kbd>Tab</kbd> to accept and <kbd>Esc</kbd> to cancel.

For the shortcuts inherited from wxMEdit, see [Keyboard shortcuts change in wxMEdit 3.2](https://github.com/wxMEdit/wxMEdit/wiki/Keyboard-shortcuts-change-in-wxMEdit-3.2).

## Portable builds

Both portable builds keep `syntax/` and `locale/` next to the executable and need no installation.

| Package | Contents | Requirements |
| --- | --- | --- |
| `wxdedit-1.0-linux-x86_64.tar.xz` | `wxdedit` with ICU, wxWidgets and libstdc++ linked statically | x86-64 Linux with GTK 3 and a glibc not older than the build machine's |
| `wxdedit-1.0-windows-x86_64.zip` | `wxdedit.exe` with ICU, wxWidgets, libcurl and the C++ runtime linked statically | 64-bit Windows; only system DLLs are used |

On Windows, settings are saved to `wxdedit.cfg` next to `wxdedit.exe` when that folder is writable, so the whole folder can be carried on a USB drive.

## Building from source

### Portable Linux binary

```sh
sudo apt install build-essential autoconf automake libtool pkg-config \
     libgtk-3-dev libcurl4-openssl-dev libboost-dev gettext curl
./build-static.sh
```

The script downloads and builds ICU and wxWidgets as static libraries, then builds wxDEdit against them. The result is a portable folder and a `.tar.xz` archive. Environment variables: `WORK` (work directory, default `~/wxdedit-build`) and `JOBS` (parallel jobs, default `nproc`).

### Portable Windows binary (cross-compiled on Linux)

```sh
sudo apt install build-essential mingw-w64 g++-mingw-w64-x86-64-posix \
     gcc-mingw-w64-x86-64-posix libboost-dev gettext curl zip
sudo update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix
sudo update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix
./build-windows.sh
```

The script cross-compiles ICU, wxWidgets (MSW), libcurl (Schannel TLS) and wxDEdit with MinGW-w64, and produces a portable folder and a `.zip` archive. `ICU_NATIVE_BUILD` can point to an existing native ICU build tree of the same version (e.g. `~/wxdedit-build/icu/source`) to skip building it again. Install `wine64` to try the result on Linux.

### Regular build with autotools

```sh
./configure
make
sudo make install
```

### Supported platforms

**Linux, BSD, macOS, OpenIndiana, other Unix-like systems and Haiku (`__WXGTK__`)**

- GNU C++ 3.x or later, or clang++ 2.8 or later
- autoconf 2.63 or later and automake 1.11.1 or later (optional)
- wxWidgets 2.8/3.0/3.2 with Unicode enabled
- Boost 1.53.0 or later
- ICU4C 50 or later
- libcurl 7.15.5 or later

**Windows, ReactOS and Wine (`__WXMSW__`)**

- MinGW/MinGW-w64 GNU C++ 3.x or later (see `build-windows.sh`), or Visual C++ 2005–2022 through the Bakefile project files
- [Bakefile](https://bakefile.org/#old-version) 0.2.9–0.2.11 (for the Bakefile build)
- wxWidgets 2.8/3.0/3.2 with Unicode enabled
- Boost 1.53.0 or later
- ICU4C 50 or later
- libcurl 7.15.5 or later

> **Note:** The Bakefile and Visual C++ files in `build/` and the packaging files in `packaging/` are inherited from wxMEdit and are not fully updated for wxDEdit yet.

## Syntax files, locale files and settings

wxDEdit looks for syntax files in `<config path>/syntax/` and for translations in `<config path>/locale/`, where `<config path>` is one of:

1. the folder of the wxDEdit executable (Windows and Unix-like systems);
2. `$HOME/.wxdedit/` (Unix-like systems);
3. `$PREFIX/share/wxdedit/` (Unix-like systems);
4. `%APPDATA%\wxdedit\` (Windows, depending on the settings).

If none of these paths contains the files, wxDEdit still runs with its built-in defaults.

When wxDEdit quits, it saves its settings to:

- `$HOME/.wxdedit/wxdedit.cfg` on Unix-like systems;
- `%APPDATA%\wxdedit\wxdedit.cfg` or `wxdedit.cfg` next to the executable on Windows, depending on the settings.

`FontWidth.dat` is saved to the same folder. It caches font width data and makes wxDEdit start much faster.

## Version history

**wxDEdit 1.0** — see [What's new in wxDEdit 1.0](#whats-new-in-wxdedit-10).

wxDEdit 1.0 is based on wxMEdit 3.2. For the changes of wxMEdit and MadEdit, see [ChangeLog](ChangeLog).

## License & AI Disclosure

wxDEdit, like wxMEdit and MadEdit, is released under the [GNU General Public License version 3](LICENSE) or (at your option) any later version.

### AI-Assisted Development Notice
Portions of the code and documentation in this editor were generated or assisted by AI tools (Vibe Coding), and subsequently reviewed, integrated, and modified by the author. 

## Authors

| Name | Role |
| --- | --- |
| Denir Li | Creator of wxDEdit |
| JiaYanwei &lt;wxmedit[at]gmail.com&gt; | Maintainer of wxMEdit |
| jerome KASPER &lt;neon.king.fr[at]gmail.com&gt; | Maintainer of wxMEdit |
| Alston Chen &lt;madedit[at]gmail.com&gt; | Creator of MadEdit |

The encoding detection and High DPI fixes were contributed by Ianus Inferus in [IanusInferus/wxMEdit](https://github.com/IanusInferus/wxMEdit).

## Links

- wxDEdit: <https://github.com/denir-li/wxDEdit>
- wxMEdit: <https://wxmedit.github.io/>
- MadEdit: <https://sourceforge.net/projects/madedit/>
- wxWidgets: <https://www.wxwidgets.org/>
- Boost: <https://www.boost.org/>
- ICU: <https://icu.unicode.org/>
- cURL: <https://curl.se/>
- Bakefile: <https://bakefile.org/#old-version>
- Code::Blocks: <https://www.codeblocks.org/>
- wxSmith: <https://wiki.codeblocks.org/index.php?title=WxSmith_plugin>
- JLH fonts: <https://jlhfonts.blogspot.com/>
- VC-LTL: <https://github.com/Chuyu-Team/VC-LTL5>
- YY-Thunks: <https://github.com/Chuyu-Team/YY-Thunks>
