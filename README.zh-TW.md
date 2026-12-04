# wxDEdit

[English](README.md) | **正體中文**

wxDEdit 是以 C++ 與 wxWidgets 撰寫的跨平台文字／十六進位編輯器，分支自 [wxMEdit](https://wxmedit.github.io/) 3.2，而 wxMEdit 是 [MadEdit](https://sourceforge.net/projects/madedit/) 的改良版。

wxDEdit 保留了 wxMEdit 的所有功能（書籤、語法高亮、自動換行、多種編碼、欄模式、十六進位模式等），並新增程式碼摺疊、單字自動完成，以及標示所有搜尋結果等功能。

- 首頁：<https://github.com/denir-li/wxDEdit>
- 目前版本：**1.0**

## 目錄

- [wxDEdit 1.0 新功能](#wxdedit-10-新功能)
- [鍵盤快速鍵](#鍵盤快速鍵)
- [免安裝版](#免安裝版)
- [從原始碼編譯](#從原始碼編譯)
- [語法檔、語系檔與設定](#語法檔語系檔與設定)
- [版本歷程](#版本歷程)
- [授權條款](#授權條款)
- [作者](#作者)
- [相關連結](#相關連結)

## wxDEdit 1.0 新功能

1. **程式碼摺疊**：支援 C/C++、Java、Shell、DOS 批次檔、UEFI Shell（`.nsh`）、Tera Term 巨集（`.ttl`）與 Procomm Plus ASPECT（`.was`）。摺疊規則定義在語法檔中（見下表），不必修改程式即可為其他語言加上摺疊。
2. **單字自動完成**：以目前檔案中的單字與該語法的關鍵字為候選，輸入 3 個字元後自動跳出清單。
3. **標示所有搜尋結果**：與 gedit 一樣，標示出所有符合搜尋文字之處。
4. **新增語法檔**：Markdown、JSON、UEFI Shell Script、Tera Term 巨集、Procomm Plus ASPECT。
5. **新名稱與新圖示**：設定改存於 `~/.wxdedit/`（Linux）或 `%APPDATA%\wxdedit\`（Windows），與 wxMEdit 分開。
6. **問題修正**
   - 修正 wxWidgets 3.x 下「在多個檔案中搜尋」、儲存語法高亮配色（如 Dark）與「插入有序序列」時出現的 assertion。
   - 修正偵測過短或二進位內容的編碼時會當掉的問題（取自 [IanusInferus/wxMEdit](https://github.com/IanusInferus/wxMEdit)）。
   - 修正 Windows 高 DPI 螢幕上編輯區字型大小錯誤、工具列圖示過小的問題（取自 [IanusInferus/wxMEdit](https://github.com/IanusInferus/wxMEdit)）。
   - 修正 Windows 版會在程式資料夾留下 `portable_test` 檔案的問題。
7. **免安裝版編譯腳本**：`build-static.sh` 可編出不依賴發行版 libicu 版本的 Linux 執行檔；`build-windows.sh` 可在 Linux 上交叉編譯出 Windows 免安裝版。
8. 正體中文翻譯已全部補完，一律改稱「正體中文」並採用臺灣慣用譯名。

### 語法檔中的摺疊規則

| 鍵值 | 說明 |
| --- | --- |
| `FoldBraces` | 開始與結束區塊的括號對，例如 `{}` |
| `FoldOpen` / `FoldClose` | 開始與結束區塊的關鍵字，例如 `if` … `fi` |
| `FoldMiddle` | 將區塊分段的關鍵字，例如 `else` |
| `FoldFirstWordOnly=Yes` | 摺疊關鍵字必須是該行的第一個單字才算數 |
| `FoldStatementStart=Yes` | 摺疊關鍵字必須位於敘述開頭才算數（例如 `;`、`&&`、`\|` 之後） |
| `FoldComment=Yes` | 可摺疊多行的區塊註解 |

## 鍵盤快速鍵

wxDEdit 新增的快速鍵：

| 快速鍵 | 功能 |
| --- | --- |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>C</kbd> | 切換游標所在處的摺疊（「檢視」選單） |
| <kbd>Alt</kbd>+<kbd>0</kbd> | 全部摺疊（「檢視」選單） |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>0</kbd> | 全部展開（「檢視」選單） |
| <kbd>Ctrl</kbd>+<kbd>Enter</kbd> | 自動完成單字（「編輯」選單） |
| <kbd>Ctrl</kbd>+<kbd>Space</kbd> | 自動完成單字（可能會被輸入法佔用） |

在自動完成清單中，以 <kbd>↑</kbd> <kbd>↓</kbd> <kbd>PgUp</kbd> <kbd>PgDn</kbd> 選擇，<kbd>Enter</kbd> 或 <kbd>Tab</kbd> 確認，<kbd>Esc</kbd> 取消。

承襲自 wxMEdit 的快速鍵請參考 [Keyboard shortcuts change in wxMEdit 3.2](https://github.com/wxMEdit/wxMEdit/wiki/Keyboard-shortcuts-change-in-wxMEdit-3.2)。

## 免安裝版

兩種免安裝版都把 `syntax/` 與 `locale/` 放在執行檔旁邊，不需要安裝。

| 檔案 | 內容 | 執行需求 |
| --- | --- | --- |
| `wxdedit-1.0-linux-x86_64.tar.xz` | 靜態連結 ICU、wxWidgets、libstdc++ 的 `wxdedit` | x86-64 Linux，需有 GTK 3，且 glibc 版本不低於編譯機器 |
| `wxdedit-1.0-windows-x86_64.zip` | 靜態連結 ICU、wxWidgets、libcurl 與 C++ runtime 的 `wxdedit.exe` | 64 位元 Windows，只使用系統內建的 DLL |

在 Windows 上，若 `wxdedit.exe` 所在資料夾可寫入，設定會存成同一資料夾中的 `wxdedit.cfg`，整個資料夾可直接放進隨身碟帶著走。

## 從原始碼編譯

### Linux 免安裝版

```sh
sudo apt install build-essential autoconf automake libtool pkg-config \
     libgtk-3-dev libcurl4-openssl-dev libboost-dev gettext curl
./build-static.sh
```

腳本會下載 ICU 與 wxWidgets 並編譯成靜態函式庫，再以它們編譯 wxDEdit，最後產生免安裝資料夾與 `.tar.xz` 壓縮檔。可用的環境變數：`WORK`（工作目錄，預設為 `~/wxdedit-build`）與 `JOBS`（平行編譯數，預設為 `nproc`）。

### Windows 免安裝版（在 Linux 上交叉編譯）

```sh
sudo apt install build-essential mingw-w64 g++-mingw-w64-x86-64-posix \
     gcc-mingw-w64-x86-64-posix libboost-dev gettext curl zip
sudo update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix
sudo update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix
./build-windows.sh
```

腳本以 MinGW-w64 交叉編譯 ICU、wxWidgets（MSW）、libcurl（Schannel TLS）與 wxDEdit，最後產生免安裝資料夾與 `.zip` 壓縮檔。可用 `ICU_NATIVE_BUILD` 指定一份已編好、相同版本的原生 ICU 編譯目錄（例如 `~/wxdedit-build/icu/source`），省去重新編譯的時間。安裝 `wine64` 後即可在 Linux 上試跑編譯結果。

### 以 autotools 一般編譯

```sh
./configure
make
sudo make install
```

### 支援平台

**Linux、BSD、macOS、OpenIndiana、其他類 Unix 系統與 Haiku（`__WXGTK__`）**

- GNU C++ 3.x 以上，或 clang++ 2.8 以上
- autoconf 2.63 以上與 automake 1.11.1 以上（選用）
- 啟用 Unicode 的 wxWidgets 2.8/3.0/3.2
- Boost 1.53.0 以上
- ICU4C 50 以上
- libcurl 7.15.5 以上

**Windows、ReactOS 與 Wine（`__WXMSW__`）**

- MinGW/MinGW-w64 GNU C++ 3.x 以上（見 `build-windows.sh`），或透過 Bakefile 專案檔使用 Visual C++ 2005–2022
- [Bakefile](https://bakefile.org/#old-version) 0.2.9–0.2.11（以 Bakefile 編譯時）
- 啟用 Unicode 的 wxWidgets 2.8/3.0/3.2
- Boost 1.53.0 以上
- ICU4C 50 以上
- libcurl 7.15.5 以上

> **注意：** `build/` 中的 Bakefile 與 Visual C++ 專案檔，以及 `packaging/` 中的封裝檔皆承襲自 wxMEdit，尚未完全針對 wxDEdit 更新。

## 語法檔、語系檔與設定

wxDEdit 會在 `<設定路徑>/syntax/` 尋找語法檔、在 `<設定路徑>/locale/` 尋找翻譯檔，`<設定路徑>` 為下列其中之一：

1. wxDEdit 執行檔所在的資料夾（Windows 與類 Unix 系統）；
2. `$HOME/.wxdedit/`（類 Unix 系統）；
3. `$PREFIX/share/wxdedit/`（類 Unix 系統）；
4. `%APPDATA%\wxdedit\`（Windows，依設定而定）。

即使上述路徑都找不到這些檔案，wxDEdit 仍可使用內建的預設值獨立執行。

wxDEdit 結束時會將設定儲存至：

- 類 Unix 系統：`$HOME/.wxdedit/wxdedit.cfg`；
- Windows：`%APPDATA%\wxdedit\wxdedit.cfg` 或執行檔旁的 `wxdedit.cfg`，依設定而定。

`FontWidth.dat` 也會存在同一個資料夾。它是字型寬度資料的快取，可大幅加快 wxDEdit 的啟動速度。

## 版本歷程

**wxDEdit 1.0**：見 [wxDEdit 1.0 新功能](#wxdedit-10-新功能)。

wxDEdit 1.0 以 wxMEdit 3.2 為基礎。wxMEdit 與 MadEdit 的修改紀錄請見 [ChangeLog](ChangeLog)。

## 授權條款與 AI 輔助開發聲明

wxDEdit 與 wxMEdit、MadEdit 相同，以 [GNU 通用公眾授權條款第 3 版](LICENSE)（或依您的選擇，任何更新的版本）釋出。

### AI 輔助開發說明
本編輯器中的部份程式碼與技術文件係透過 AI 工具輔助生成 (Vibe Coding)，並由專案作者進行審查、架構整合與人工修改調整。

## 作者

| 姓名 | 角色 |
| --- | --- |
| Denir Li | wxDEdit 作者 |
| JiaYanwei &lt;wxmedit[at]gmail.com&gt; | wxMEdit 維護者 |
| jerome KASPER &lt;neon.king.fr[at]gmail.com&gt; | wxMEdit 維護者 |
| Alston Chen &lt;madedit[at]gmail.com&gt; | MadEdit 作者 |

編碼偵測與高 DPI 的修正由 Ianus Inferus 貢獻，出自 [IanusInferus/wxMEdit](https://github.com/IanusInferus/wxMEdit)。

## 相關連結

- wxDEdit：<https://github.com/denir-li/wxDEdit>
- wxMEdit：<https://wxmedit.github.io/>
- MadEdit：<https://sourceforge.net/projects/madedit/>
- wxWidgets：<https://www.wxwidgets.org/>
- Boost：<https://www.boost.org/>
- ICU：<https://icu.unicode.org/>
- cURL：<https://curl.se/>
- Bakefile：<https://bakefile.org/#old-version>
- Code::Blocks：<https://www.codeblocks.org/>
- wxSmith：<https://wiki.codeblocks.org/index.php?title=WxSmith_plugin>
- JLH 字型：<https://jlhfonts.blogspot.com/>
- VC-LTL：<https://github.com/Chuyu-Team/VC-LTL5>
- YY-Thunks：<https://github.com/Chuyu-Team/YY-Thunks>
