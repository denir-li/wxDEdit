# wxDEdit

**English** | [正體中文](README.zh-TW.md)

wxDEdit is a cross-platform text/hex editor written in C++ and wxWidgets. It is a fork of [wxMEdit](https://wxmedit.github.io/) 3.2, which is an improved version of [MadEdit](https://sourceforge.net/projects/madedit/).

wxDEdit keeps every feature of wxMEdit (bookmarks, syntax highlighting, word wrap, a wide range of encodings, column mode, hex mode and more) and adds code folding, word auto-completion and highlighting of all search matches.

- Homepage: <https://github.com/denir-li/wxDEdit>
- Current version: **2.1**

## Contents

- [What's new in wxDEdit 2.1](#whats-new-in-wxdedit-21)
- [What's new in wxDEdit 2.0](#whats-new-in-wxdedit-20)
- [What's new in wxDEdit 1.2](#whats-new-in-wxdedit-12)
- [What's new in wxDEdit 1.1](#whats-new-in-wxdedit-11)
- [What's new in wxDEdit 1.0](#whats-new-in-wxdedit-10)
- [Word completion](#word-completion)
- [Keyboard shortcuts](#keyboard-shortcuts)
- [Portable builds](#portable-builds)
- [Building from source](#building-from-source)
- [Syntax files, locale files and settings](#syntax-files-locale-files-and-settings)
- [Version history](#version-history)
- [License & AI Disclosure](#license--ai-disclosure)
- [Authors](#authors)
- [Links](#links)

## What's new in wxDEdit 2.1

1. **OPL syntax highlighting and folding**: OPL (Open Programming Language) of the Psion SIBO/EPOC computers (Series 3, Series 5/5mx, Revo, netBook, Oregon Scientific OsariS…) and Symbian.
   - Files: `.opl`, `.tpl`, `.oph` and `.oxh`; keywords are case-insensitive, and `$`, `%` and `&` are part of names (`CHR$`, `count&`, `KTrue%`).
   - The 279 commands and functions are those of the [OpoLua](https://github.com/inseven/opolua) compiler (graphics `gXXX`, dialogs `dXXX`, menus `mXXX`, I/O, databases, sprites…), the 524 constants those of `CONST.OPH` (EPOC R5), e.g. `KKeyEsc%` and `KRgbRed&`.
   - Strings with `""` inside, hex numbers such as `&7FFF0000`, and `REM` comments at the start of a line or after `:`.
   - `PROC`/`ENDP`, `IF`/`ELSEIF`/`ELSE`/`ENDIF`, `WHILE`/`ENDWH`, `DO`/`UNTIL`, `VECTOR`/`ENDV` and `APP`/`ENDA` blocks fold; a block written on one line (`IF k%=3 : CONTINUE : ENDIF`) has no fold marker.
2. **New syntax file option `LineCommentWholeWord=Yes`**: a line comment starts only when its leader is a whole word, so OPL `REM` is a comment but the `rem` in `premium%` is not.
3. **Portable Linux arm64 (aarch64) build** `wxdedit-2.1-linux-aarch64.tar.xz`, for arm64 Linux with GTK 3 and glibc 2.38 or newer (Debian 13, Mobian, Ubuntu 24.04, Raspberry Pi OS 64-bit…). It is cross-compiled on x86-64: see [Portable Linux arm64 binary](#portable-linux-arm64-binary-cross-compiled-on-x86-64).
4. **Source code documentation**: the main parts of the source code have Doxygen comments in English and Traditional Chinese; run `doxygen` to generate the API documentation (see [Source code documentation](#source-code-documentation)).

## What's new in wxDEdit 2.0

1. **Multiple insertion points**: in text mode, <kbd>Ctrl</kbd>+click adds an insertion point (caret) at the clicked position, anywhere in the file; the status bar shows how many there are (*Carets: 3*).
   - Typing, <kbd>Backspace</kbd>, <kbd>Delete</kbd>, <kbd>Enter</kbd>, <kbd>Tab</kbd> and *Paste* act at every insertion point, and one *Undo* restores all of them.
   - When the clipboard holds as many lines as there are insertion points, *Paste* puts one line at each (in file order); otherwise the whole text is pasted at each.
   - <kbd>Ctrl</kbd>+click on an insertion point removes it; <kbd>Esc</kbd>, a click without <kbd>Ctrl</kbd>, moving the caret or any other command goes back to a single caret. <kbd>Ctrl</kbd>+drag still selects text.
   - Within this limited mode, Enter does not indent automatically, there is no auto completion and the overwrite mode is not used.
2. **Compare files and patches** (*Tools* menu), like Meld:
   - *Compare Files...* (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>) shows two documents side by side: open documents (also unsaved changes) or files on disk. Changed lines are blue, the changed characters inside them darker; added lines green, removed lines red; the rows stay aligned and the bar on the right shows all the differences of the file.
   - *Previous/Next Difference* (<kbd>Alt</kbd>+<kbd>↑</kbd>/<kbd>↓</kbd> or <kbd>Shift</kbd>+<kbd>F8</kbd>/<kbd>F8</kbd>), *Ignore White Space*, *Ignore Case*.
   - The ▶ and ◀ buttons between the two sides copy a block to the right or to the left (*Undo Merge*: <kbd>Ctrl</kbd>+<kbd>Z</kbd>); *Save Left* / *Save Right* write the result into the document and save it.
   - *Export Patch...* saves the differences as a unified diff (`diff -u` / `git diff` format, works with `patch` and `git apply`).
   - *Apply Patch...* applies a unified diff to the files it names (looked up next to the patch or the current file, `a/` `b/` prefixes removed) or to the current document. A hunk whose lines moved is applied where its lines are now (the offset is reported); the hunks that cannot be applied are listed. The result is not saved, so it can be checked first and undone with one *Undo*.
   - *View Patch...* shows each original file next to the patched text; the ◀ buttons apply only the chosen hunks to the original (*Save Original*). Without the original file, the parts written in the patch are shown.
3. **New icons**: all toolbar and menu icons were redrawn in the flat, rounded style and the colors of the wxDEdit application icon, readable on light and dark toolbars. They are anti-aliased PNG images with a 2× version, so they stay sharp on HiDPI screens. The sources are SVG files in `images/toolbar`; `tools/mk_icons.py` renders them (needs `rsvg-convert`) into `src/wxm/toolbar_icons.h`.

## What's new in wxDEdit 1.2

1. **Linux logs**: the new *Linux Log (dmesg/syslog)* syntax highlights `dmesg` output, `syslog`, `messages`, `kern.log` and `*.log` files:
   - errors (`error`, `failed`, `fault`, `Wrong`, `NULL`, `timeout`, `Hang`, `BUG`, `Call Trace`…) in red and warnings (`warning`, `reset`, `reboot`, `Recovery`, `missed`, `skipped`, `corrected`…) in orange;
   - Intel NIC and platform drivers (`e1000e`, `igb`, `igc`, `ixgbe`, `i40e`, `ice`, `iTCO_wdt`, `i801_smbus`, `nct6775`, `aesni_intel`…) in blue;
   - error sources and devices (`AER`, `pcieport`, `pci_bus`, `PCIe`, `ASPM`, `BIOS`, `IRQ`, `NVM`, `PHY`, `MAC`, `NIC`, `Bypass`, `LLCF`, `ttyS0`…`ttyS7`, `mce`, `EDAC`, `ata1`…`ata16`, `nvme`, `udev`, `fsck`…) in purple, and the fields of PCIe AER, MCE and libata error reports (`severity`, `RxErr`, `BadTLP`, `Emask`, `SErr`, `DRDY`, `UNC`…) in gold;
   - states (`loaded`, `active`, `enabled`, `disabled`, `reserved`, `renamed`, `mounted`, `unmounted`, `re-mounted`…) in sea green, and `Linux`, `version`, `debug` in steel blue.

   It also highlights the output of **smartctl, nvme-cli, hdparm, ethtool, dmidecode, biosdecode, fdisk and gpart**: counters of defects and errors (`Reallocated_Sector_Ct`, `Current_Pending_Sector`, `UDMA_CRC_Error_Count`, `media_errors`, `unsafe_shutdowns`, `rx_crc_errors`, `rx_missed_errors`, `tx_timeout_count`…) in tomato red, device information (`Model`, `Serial`, `Firmware`, `Power_On_Hours`, `percentage_used`, `Speed`, `Duplex`, `Handle`, `Manufacturer`, `UUID`, `Disklabel`, `Partition`…) in brown, and `PASSED`, `PASS`, `Completed`, `yes` in green. Save the output with the name of the command (`smartctl.txt`, `lspci.txt`, `nvme.log`, `ethtool.txt`, `dmidecode.txt`…) or as a `.log` file; the output of smartctl, dmidecode, biosdecode, `nvme smart-log`/`error-log` and gpart is also recognized by its first line.

   In the output of **lspci -vvv**, the error bits of the `DevSta`, `UESta` and `CESta` lines are red when set (`CorrErr+`, `UnsupReq+`, `RxErr+`, `BadTLP+`, `BadDLLP+`, `Rollover+`, `Timeout+`, `AdvNonFatalErr+`…) and green when clear (`CorrErr-`…, also `AuxPwr-` and `TransPend-`), while the same names in `DevCtl`, `UEMsk`, `UESvrt` and `CEMsk` (settings, not errors) are not colored. Signaled or received aborts and errors in the `Status` lines (`>TAbort+`, `<MAbort+`, `>SERR+`, `<PERR+`…), `TrErr+`, the root port error status (`RootSta`: `CERcvd+`, `UERcvd+`, `FatalMsg+`…), `PowerFlt+` and a `(downgraded)` link speed or width are red as well.

   These colors stay the same with every color scheme (new syntax option `SchemeKeywordColors=No`).
2. **Right margin**: *View > Show Right Margin* (<kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd>) draws a vertical line at column 80, the width of a standard 80×24 terminal, like gedit. The column is set in *Tools > Options > Edit*.
3. **Indentation Spaces To Tab Chars**: *Edit > Advanced > Indentation Spaces To Tab Chars...* converts the indentation of the selected lines, or of the whole file, to Tab chars. You choose how many spaces make one Tab (default: the indent width). Spaces left over after the Tabs are kept for alignment, other spaces in the lines are not changed, and one Undo restores the text.
4. **Open Terminal Here**: opens a terminal in the directory of the current file, from the toolbar, *File > Open Terminal Here*, <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>T</kbd> or the right-click menu of the editor.
   - Linux: `$TERMINAL`, the system default terminal (`x-terminal-emulator`), GNOME Terminal, Konsole, Xfce Terminal, MATE Terminal, LXTerminal… or xterm, whichever is found first.
   - Windows: Windows Terminal if it is installed, otherwise the command prompt.
   - Another terminal can be set in *Tools > Options > General > Terminal Command*; `%d` is replaced with the directory, e.g. `gnome-terminal --working-directory=%d`.
5. **Find**: *Find Next* and *Find Previous* (<kbd>F3</kbd>) show which match is selected and how many there are, e.g. `Match 2 / 7` (for files up to 16 MB); the fields of the status bar are only as wide as their text, so the message fits even in a narrow window. With a dark theme the messages of the Find dialog, such as the result of *Count*, use lighter colors that are easier to read.

## What's new in wxDEdit 1.1

1. **minicom runscript**: syntax highlighting and folding of `expect { … }` blocks. Files named `*.runscript` or `*.minicom`, or starting with `#!…/runscript`, use it.
2. **More code folding**: Python (by indentation; triple-quoted strings fold as block comments) and JavaScript, e.g. [ScriptCommunicator](https://github.com/szieke/ScriptCommunicator_serial-terminal) scripts.
3. **Word completion**
   - The number of characters typed before the list pops up can be set in *Tools > Options > Edit* (1–10, default 3).
   - Words of all open files are offered, not only those of the current file (can be turned off in Options).
   - User dictionaries add your own words and phrases (see [Word completion](#word-completion)).
4. **Dark is the default color scheme.** Syntaxes whose colors you have saved keep them. To return a syntax to the light colors, open *Tools > Syntax Highlighting Settings*, choose the syntax, load the scheme *Default*, and click OK. Keyword colors of the Dark scheme are now readable on its black background. The word completion list follows the colors of the editor, so it is dark too. The menus, toolbar, tabs, status bar and dialogs are dark as well; choose *Follow the system*, *Light* or *Dark* in *Tools > Options > General > Theme of User Interface* (takes effect after restarting wxDEdit). Under Linux this uses the dark variant of the GTK theme, which must have one (Yaru and Adwaita do). Under Windows 10/11 it uses the dark mode of wxWidgets 3.3, which is still experimental and has not been tested on real Windows yet.
5. **Tab and indent width default to 4 columns** (was 8), in *Tools > Options > Edit*. A width you have already set is kept.
6. **Fixes**
   - A block comment starting with a quote (Python `"""`) was parsed as a string in the following lines.
   - Under Linux, <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>0</kbd> (Unfold All) did not work and typed `)` instead.
   - Markdown: a backslash at the end of inline code (e.g. `C:\dir\`) made the rest of the file look like code.
   - XML/HTML: after a tag that starts and ends in the same line, the following lines were treated as inside the tag, so comments were not recognized and an apostrophe (e.g. in `notification's`) colored the rest of the file as a string. This bug came from wxMEdit.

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
| `FoldIndent=Yes` | Blocks are defined by indentation (Python): a line opens a block when the next code line is indented deeper |

Other option (2.1): `LineCommentWholeWord=Yes` makes a line comment start only when its leader is a whole word (OPL `REM`).

## Word completion

The completion list offers, in this order of sources:

1. words of the current file and of the other open files (words of 3 to 64 letters, digits or `_`);
2. keywords of the current syntax;
3. entries of the user dictionaries.

The list pops up automatically after the set number of characters (*Edit > Auto-Complete While Typing* turns this on and off), or at any time with <kbd>Ctrl</kbd>+<kbd>Enter</kbd>.

**User dictionaries** are UTF-8 text files with one word or phrase per line; lines starting with `#` are comments. Entries may contain other characters such as `.` or `(`, e.g. `scriptThread.appendTextToConsole`.

| File | Used for |
| --- | --- |
| `common.dic` | all files |
| `<syntax>.dic` | files of one syntax, named after the syntax file: `python.dic` for `syntax_python.syn`, `javascript.dic`, `minicom.dic`, `cpp.dic`… |

*Edit > Edit Dictionary for Completion* creates and opens the dictionary of all files or of the current syntax; changes are used after saving. `.dic` files are shown with the *Completion Dictionary* syntax, which highlights the comments. The files are kept in the `dict/` folder of the configuration folder (`~/.wxdedit/dict/` on Linux, `dict\` next to `wxdedit.exe` or in `%APPDATA%\wxdedit\` on Windows). Dictionaries in `dict/` next to the executable are also read.

## Keyboard shortcuts

Shortcuts added in wxDEdit:

| Shortcut | Action |
| --- | --- |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>C</kbd> | Toggle the fold at the caret (View menu) |
| <kbd>Alt</kbd>+<kbd>0</kbd> | Fold all (View menu) |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>0</kbd> | Unfold all (View menu) |
| <kbd>Ctrl</kbd>+<kbd>Enter</kbd> | Complete word (Edit menu) |
| <kbd>Ctrl</kbd>+<kbd>Space</kbd> | Complete word (may be taken by the input method) |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd> | Show the right margin (View menu) |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>T</kbd> | Open a terminal in the directory of the file (File menu) |
| <kbd>Ctrl</kbd>+click | Add or remove an insertion point (text mode) |
| <kbd>Esc</kbd> | Back to a single insertion point |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd> | Compare files (Tools menu) |

In the completion list, use <kbd>↑</kbd> <kbd>↓</kbd> <kbd>PgUp</kbd> <kbd>PgDn</kbd> to select, <kbd>Enter</kbd> or <kbd>Tab</kbd> to accept and <kbd>Esc</kbd> to cancel.

For the shortcuts inherited from wxMEdit, see [Keyboard shortcuts change in wxMEdit 3.2](https://github.com/wxMEdit/wxMEdit/wiki/Keyboard-shortcuts-change-in-wxMEdit-3.2).

## Portable builds

All portable builds keep `syntax/` and `locale/` next to the executable and need no installation.

| Package | Contents | Requirements |
| --- | --- | --- |
| `wxdedit-2.1-linux-x86_64.tar.xz` | `wxdedit` with ICU, wxWidgets and libstdc++ linked statically | x86-64 Linux with GTK 3 and a glibc not older than the build machine's |
| `wxdedit-2.1-linux-aarch64.tar.xz` | the same for 64-bit ARM | arm64 (aarch64) Linux with GTK 3 and glibc 2.38 or newer, e.g. Debian 13, Mobian, Ubuntu 24.04, Raspberry Pi OS (64-bit) |
| `wxdedit-2.1-windows-x86_64.zip` | `wxdedit.exe` with ICU, wxWidgets, libcurl and the C++ runtime linked statically | 64-bit Windows; only system DLLs are used |

On Windows, settings are saved to `wxdedit.cfg` next to `wxdedit.exe` when that folder is writable, so the whole folder can be carried on a USB drive.

## Building from source

### Portable Linux binary

```sh
sudo apt install build-essential autoconf automake libtool pkg-config \
     libgtk-3-dev libcurl4-openssl-dev libboost-dev gettext curl
./build-static.sh
```

The script downloads and builds ICU and wxWidgets as static libraries, then builds wxDEdit against them. The result is a portable folder and a `.tar.xz` archive. Environment variables: `WORK` (work directory, default `~/wxdedit-build`) and `JOBS` (parallel jobs, default `nproc`).

### Portable Linux arm64 binary (cross-compiled on x86-64)

```sh
sudo dpkg --add-architecture arm64
# Ubuntu only: add http://ports.ubuntu.com/ubuntu-ports/ with "Architectures: arm64" to the apt sources
# (and "Architectures: amd64 i386" to the existing ones); Debian's archive has all architectures
sudo apt update
sudo apt install --no-install-recommends g++-aarch64-linux-gnu qemu-user-static
./make-sysroot.sh                                     # DEBARCH=arm64, SYSROOT=~/sysroot-arm64
HOST=aarch64-linux-gnu SYSROOT=~/sysroot-arm64 \
    ICU_NATIVE_BUILD=~/wxdedit-build/icu/source ./build-static.sh
```

`make-sysroot.sh` downloads the arm64 GTK 3 and libcurl development packages with their dependencies and extracts them into a sysroot, without installing them (installing `libgtk-3-dev:arm64` with apt would replace the host's python3 with the arm64 one). `build-static.sh` then cross-compiles ICU, wxWidgets and wxDEdit; `ICU_NATIVE_BUILD` is the ICU tree of a native build (run `./build-static.sh` once without `HOST`). The result can be tried on x86-64 with `qemu-user-static`.

### Portable Windows binary (cross-compiled on Linux)

```sh
sudo apt install build-essential mingw-w64 g++-mingw-w64-x86-64-posix \
     gcc-mingw-w64-x86-64-posix libboost-dev gettext curl zip
sudo update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix
sudo update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix
./build-windows.sh
```

The script cross-compiles ICU, wxWidgets 3.3 (MSW, needed for the dark mode), libcurl (Schannel TLS) and wxDEdit with MinGW-w64, and produces a portable folder and a `.zip` archive. `ICU_NATIVE_BUILD` can point to an existing native ICU build tree of the same version (e.g. `~/wxdedit-build/icu/source`) to skip building it again. Install `wine64` to try the result on Linux.

### Regular build with autotools

```sh
./configure
make
sudo make install
```

### Source code documentation

The main parts of the source code (syntax engine, text buffer, editor control, search, compare window, main window) have Doxygen comments in English and Traditional Chinese. Run `doxygen` in the source directory to generate the API documentation in `doc/api/html/index.html`.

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
- wxWidgets 2.8/3.0/3.2/3.3 with Unicode enabled (3.3 for the dark user interface)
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

- **wxDEdit 2.1**: syntax highlighting and folding for OPL (Open Programming Language) of the Psion SIBO/EPOC computers (Series 3, Series 5/5mx, Revo, netBook, Oregon Scientific OsariS…) and Symbian: `.opl`, `.tpl`, `.oph` and `.oxh` files; the commands and functions are those of the [OpoLua](https://github.com/inseven/opolua) compiler, the constants those of `CONST.OPH`; `PROC`/`ENDP`, `IF`/`ENDIF`, `WHILE`/`ENDWH`, `DO`/`UNTIL`, `VECTOR`/`ENDV` and `APP`/`ENDA` blocks fold. The main parts of the source code have Doxygen comments in English and Traditional Chinese (`Doxyfile`).
- **wxDEdit 2.0.1**: fixes a hang when pasting from LibreOffice (and other programs that are slow to answer clipboard requests) on Linux.
- **wxDEdit 2.0**: see [What's new in wxDEdit 2.0](#whats-new-in-wxdedit-20).
- **wxDEdit 1.2**: see [What's new in wxDEdit 1.2](#whats-new-in-wxdedit-12).
- **wxDEdit 1.1**: see [What's new in wxDEdit 1.1](#whats-new-in-wxdedit-11).
- **wxDEdit 1.0**: see [What's new in wxDEdit 1.0](#whats-new-in-wxdedit-10).

wxDEdit is based on wxMEdit 3.2. For the changes of wxMEdit and MadEdit, see [ChangeLog](ChangeLog).

## License & AI Disclosure

wxDEdit, like wxMEdit and MadEdit, is released under the [GNU General Public License version 3](LICENSE) or (at your option) any later version.

### AI-Assisted Development Notice
Portions of the code and documentation in this editor were generated or assisted by AI tools (Vibe Coding), and subsequently reviewed, integrated, and modified by the author. 

## Authors

| Name | Role |
| --- | --- |
| Denir Li | Creator of wxDEdit |
| JiaYanwei &lt;wxmedit@gmail.com&gt; | Maintainer of wxMEdit |
| jerome KASPER &lt;neon.king.fr@gmail.com&gt; | Maintainer of wxMEdit |
| Alston Chen &lt;madedit@gmail.com&gt; | Creator of MadEdit |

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
