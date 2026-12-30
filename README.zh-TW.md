# wxDEdit

[English](README.md) | **正體中文**

wxDEdit 是以 C++ 與 wxWidgets 撰寫的跨平台文字／十六進位編輯器，分支自 [wxMEdit](https://wxmedit.github.io/) 3.2，而 wxMEdit 是 [MadEdit](https://sourceforge.net/projects/madedit/) 的改良版。

wxDEdit 保留了 wxMEdit 的所有功能（書籤、語法高亮、自動換行、多種編碼、欄模式、十六進位模式等），並新增程式碼摺疊、單字自動補齊，以及標示所有搜尋結果等功能。

- 首頁：<https://github.com/denir-li/wxDEdit>
- 目前版本：**2.1**

## 目錄

- [wxDEdit 2.1 新功能](#wxdedit-21-新功能)
- [wxDEdit 2.0 新功能](#wxdedit-20-新功能)
- [wxDEdit 1.2 新功能](#wxdedit-12-新功能)
- [wxDEdit 1.1 新功能](#wxdedit-11-新功能)
- [wxDEdit 1.0 新功能](#wxdedit-10-新功能)
- [單字自動補齊](#單字自動補齊)
- [鍵盤快速鍵](#鍵盤快速鍵)
- [免安裝版](#免安裝版)
- [從原始碼編譯](#從原始碼編譯)
- [語法檔、語系檔與設定](#語法檔語系檔與設定)
- [版本歷程](#版本歷程)
- [授權條款與 AI 輔助開發聲明](#授權條款與-ai-輔助開發聲明)
- [作者](#作者)
- [相關連結](#相關連結)

## wxDEdit 2.1 新功能

1. **OPL 語法高亮度與摺疊**：支援 Psion SIBO／EPOC 系列（Series 3、Series 5/5mx、Revo、netBook、Oregon Scientific OsariS…）與 Symbian 的 OPL（Open Programming Language）。
   - 副檔名：`.opl`、`.tpl`、`.oph`、`.oxh`；關鍵字不分大小寫，`$`、`%`、`&` 視為名稱的一部分（`CHR$`、`count&`、`KTrue%`）。
   - 279 個指令與函式取自 [OpoLua](https://github.com/inseven/opolua) 編譯器（圖形 `gXXX`、對話盒 `dXXX`、選單 `mXXX`、I/O、資料庫、sprite…），524 個常數取自 `CONST.OPH`（EPOC R5），例如 `KKeyEsc%`、`KRgbRed&`。
   - 支援字串中以 `""` 表示引號、`&7FFF0000` 這類十六進位數字，以及位於行首或 `:` 之後的 `REM` 註解。
   - 可摺疊 `PROC`/`ENDP`、`IF`/`ELSEIF`/`ELSE`/`ENDIF`、`WHILE`/`ENDWH`、`DO`/`UNTIL`、`VECTOR`/`ENDV`、`APP`/`ENDA` 區塊；寫在同一行的區塊（`IF k%=3 : CONTINUE : ENDIF`）不會出現摺疊標記。
2. **語法檔新選項 `LineCommentWholeWord=Yes`**：行註解的起始字串必須是完整的字才算註解，因此 OPL 的 `REM` 是註解，但 `premium%` 中的 `rem` 不是。
3. **Linux arm64（aarch64）免安裝版** `wxdedit-2.1-linux-aarch64.tar.xz`，適用於有 GTK 3 與 glibc 2.38 以上的 arm64 Linux（Debian 13、Mobian、Ubuntu 24.04、Raspberry Pi OS 64 位元…）。此版本在 x86-64 上交叉編譯，請參閱 [Linux arm64 免安裝版](#linux-arm64-免安裝版在-x86-64-上交叉編譯)。
4. **原始碼文件**：原始碼的主要部分加上英文與正體中文的 Doxygen 註解；執行 `doxygen` 即可產生 API 文件（參閱[原始碼文件](#原始碼文件)）。

## wxDEdit 2.0 新功能

1. **多重插入點**：在文字模式下，<kbd>Ctrl</kbd>+滑鼠點擊可在檔案中的任意位置新增插入點（游標），狀態列會顯示插入點數量（「插入點：3」）。
   - 輸入文字、<kbd>Backspace</kbd>、<kbd>Delete</kbd>、<kbd>Enter</kbd>、<kbd>Tab</kbd> 與「貼上」會同時作用在每個插入點，按一次「還原」即可全部復原。
   - 剪貼簿的行數與插入點數量相同時，「貼上」會依檔案中的順序在每個插入點各貼上一行；否則在每個插入點貼上完整內容。
   - 在插入點上再按 <kbd>Ctrl</kbd>+點擊可移除該插入點；按 <kbd>Esc</kbd>、不按 <kbd>Ctrl</kbd> 直接點擊、移動游標或執行其他指令，都會回到單一游標。<kbd>Ctrl</kbd>+拖曳仍是選取文字。
   - 這是受限的模式：Enter 不會自動縮排，不顯示自動補齊，也不使用覆寫模式。
2. **比較檔案與 Patch**（「工具」選單），類似 Meld：
   - 「比較檔案...」（<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>）並排顯示兩份文件，可選擇已開啟的文件（包含尚未儲存的修改）或磁碟上的檔案。修改的行以藍色標示、行內改變的字元以較深的藍色標示，新增的行為綠色、刪除的行為紅色；兩邊的行保持對齊，右側的長條會顯示整個檔案的所有差異。
   - 「上一個差異／下一個差異」（<kbd>Alt</kbd>+<kbd>↑</kbd>/<kbd>↓</kbd> 或 <kbd>Shift</kbd>+<kbd>F8</kbd>/<kbd>F8</kbd>）、「忽略空白」、「忽略大小寫」。
   - 兩邊中間的 ▶、◀ 按鈕可將區塊複製到右邊或左邊（「復原合併」：<kbd>Ctrl</kbd>+<kbd>Z</kbd>）；「儲存左邊／儲存右邊」會將結果寫回文件並存檔。
   - 「導出 Patch...」將差異存成 unified diff（`diff -u`／`git diff` 格式，可用 `patch` 與 `git apply` 套用）。
   - 「套用 Patch...」將 unified diff 套用到其中指定的檔案（在 Patch 或目前檔案所在目錄尋找，會去除 `a/`、`b/` 前置路徑）或目前的文件。行位置有移動的區塊會套用在目前的位置（並顯示偏移量），無法套用的區塊會列出。結果不會自動儲存，可先檢查，按一次「還原」即可復原。
   - 「檢視 Patch...」並排顯示每個原始檔案與套用 Patch 後的內容，用 ◀ 按鈕可只將選擇的區塊套用到原始檔案（「儲存原始檔」）。找不到原始檔案時，會顯示 Patch 中記錄的片段。
3. **新圖示**：工具列與選單的圖示全部依 wxDEdit 程式圖示的扁平、圓角風格與配色重新繪製，在淺色與深色工具列上都清楚易辨。圖示為反鋸齒的 PNG 圖片並附 2 倍大小版本，在高解析度 (HiDPI) 螢幕上也很清晰。原始檔為 `images/toolbar` 裡的 SVG，由 `tools/mk_icons.py`（需要 `rsvg-convert`）轉換為 `src/wxm/toolbar_icons.h`。

## wxDEdit 1.2 新功能

1. **Linux 記錄檔**：新的「Linux 記錄檔 (dmesg/syslog)」語法會標示 `dmesg` 輸出、`syslog`、`messages`、`kern.log` 與 `*.log` 檔案：
   - 錯誤（`error`、`failed`、`fault`、`Wrong`、`NULL`、`timeout`、`Hang`、`BUG`、`Call Trace`…）以紅色、警告（`warning`、`reset`、`reboot`、`Recovery`、`missed`、`skipped`、`corrected`…）以橘色標示；
   - Intel 網路卡與平台驅動程式（`e1000e`、`igb`、`igc`、`ixgbe`、`i40e`、`ice`、`iTCO_wdt`、`i801_smbus`、`nct6775`、`aesni_intel`…）以藍色標示；
   - 錯誤來源與裝置（`AER`、`pcieport`、`pci_bus`、`PCIe`、`ASPM`、`BIOS`、`IRQ`、`NVM`、`PHY`、`MAC`、`NIC`、`Bypass`、`LLCF`、`ttyS0`…`ttyS7`、`mce`、`EDAC`、`ata1`…`ata16`、`nvme`、`udev`、`fsck`…）以紫色標示，PCIe AER、MCE 與 libata 錯誤報告的欄位（`severity`、`RxErr`、`BadTLP`、`Emask`、`SErr`、`DRDY`、`UNC`…）以金色標示；
   - 狀態（`loaded`、`active`、`enabled`、`disabled`、`reserved`、`renamed`、`mounted`、`unmounted`、`re-mounted`…）以海綠色標示，`Linux`、`version`、`debug` 以鋼藍色標示。

   也會標示 **smartctl、nvme-cli、hdparm、ethtool、dmidecode、biosdecode、fdisk 與 gpart** 的輸出：瑕疵與錯誤計數（`Reallocated_Sector_Ct`、`Current_Pending_Sector`、`UDMA_CRC_Error_Count`、`media_errors`、`unsafe_shutdowns`、`rx_crc_errors`、`rx_missed_errors`、`tx_timeout_count`…）以番茄紅標示，裝置資訊（`Model`、`Serial`、`Firmware`、`Power_On_Hours`、`percentage_used`、`Speed`、`Duplex`、`Handle`、`Manufacturer`、`UUID`、`Disklabel`、`Partition`…）以棕色標示，`PASSED`、`PASS`、`Completed`、`yes` 以綠色標示。輸出請以指令名稱存檔（`smartctl.txt`、`lspci.txt`、`nvme.log`、`ethtool.txt`、`dmidecode.txt`…）或存成 `.log` 檔；smartctl、dmidecode、biosdecode、`nvme smart-log`／`error-log` 與 gpart 的輸出也能由第一行辨識。

   在 **lspci -vvv** 的輸出中，`DevSta`、`UESta` 與 `CESta` 這幾行的錯誤位元在設定時（`CorrErr+`、`UnsupReq+`、`RxErr+`、`BadTLP+`、`BadDLLP+`、`Rollover+`、`Timeout+`、`AdvNonFatalErr+`…）以紅色標示、未設定時（`CorrErr-`…，以及 `AuxPwr-`、`TransPend-`）以綠色標示；`DevCtl`、`UEMsk`、`UESvrt` 與 `CEMsk` 裡同名的項目是設定值而非錯誤，因此不上色。`Status` 行裡送出或收到的中止與錯誤（`>TAbort+`、`<MAbort+`、`>SERR+`、`<PERR+`…）、`TrErr+`、Root Port 的錯誤狀態（`RootSta`：`CERcvd+`、`UERcvd+`、`FatalMsg+`…）、`PowerFlt+`，以及連結速度或寬度的 `(downgraded)` 也以紅色標示。

   不論套用哪種配色，這些顏色都維持不變（新的語法設定 `SchemeKeywordColors=No`）。
2. **右邊界線**：「檢視 > 顯示右邊界線」（<kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd>）會和 gedit 一樣，在第 80 個字元處（標準 80×24 終端機的寬度）顯示一條垂直線。位置可在「工具 > 選項 > 編輯」設定。
3. **縮排空格轉為定位符號(Tab)**：「編輯 > 進階 > 縮排空格轉為定位符號(Tab)...」會將選取行或整個檔案的縮排轉為定位符號(Tab)，可自訂幾個空格轉為一個 Tab（預設為縮排寬度）。Tab 之後剩餘的空格會保留作為對齊，行內其他空格不受影響，按一次「還原」即可復原。
4. **在此開啟終端機**：可從工具列、「檔案 > 在此開啟終端機」、<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>T</kbd> 或編輯區的右鍵選單，在目前檔案所在目錄開啟終端機。
   - Linux：依序尋找 `$TERMINAL`、系統預設終端機（`x-terminal-emulator`）、GNOME Terminal、Konsole、Xfce Terminal、MATE Terminal、LXTerminal…或 xterm，使用最先找到的一個。
   - Windows：有安裝 Windows Terminal 時使用它，否則使用命令提示字元。
   - 可在「工具 > 選項 > 一般 > 終端機指令」指定其他終端機；`%d` 會替換為檔案所在目錄，例如 `gnome-terminal --working-directory=%d`。
5. **尋找**：「尋找下一個」與「尋找上一個」（<kbd>F3</kbd>）會顯示目前選取的是第幾個符合的字串、總共有幾個，例如「第 2 個 / 共 7 個」（適用於 16 MB 以內的檔案）；狀態列各欄位改為依內容調整寬度，視窗較窄時也能完整顯示。使用暗色佈景時，「尋找」對話框的訊息（例如「計算次數」的結果）改用較淺、較易辨識的顏色。

## wxDEdit 1.1 新功能

1. **minicom runscript**：支援語法高亮，並可摺疊 `expect { … }` 區塊。檔名為 `*.runscript`、`*.minicom`，或第一行為 `#!…/runscript` 的檔案會自動套用。
2. **更多語言的程式碼摺疊**：Python（依縮排摺疊；三引號字串視為區塊註解，也可摺疊）與 JavaScript，例如 [ScriptCommunicator](https://github.com/szieke/ScriptCommunicator_serial-terminal) 的腳本。
3. **單字自動補齊**
   - 可在「工具 > 選項 > 編輯」設定輸入幾個字元後才跳出候選列表（1–10，預設為 3）。
   - 候選字涵蓋所有開啟中的檔案，而不只是目前的檔案（可在選項中關閉）。
   - 可用使用者字典加入自訂的常用字詞（見[單字自動補齊](#單字自動補齊)）。
4. **預設配色改為 Dark。** 已儲存過配色的語法維持原設定。若想讓某個語法恢復淺色配色，請開啟「工具 > 語法高亮度設定」，選擇該語法後載入 *Default* 配色，再按「確認」。Dark 配色中原本在黑底上看不清楚的關鍵字顏色也一併調整。單字自動補齊的候選字列表也會跟著編輯區的配色顯示為暗色系。選單、工具列、分頁、狀態列與對話框也會顯示為深色；可在「工具 > 選項 > 一般 > 介面主題」選擇「跟隨系統」、「淺色」或「深色」（重新啟動 wxDEdit 後生效）。Linux 版使用 GTK 佈景主題的深色版本，佈景主題需提供深色版本（Yaru 與 Adwaita 皆有）；Windows 10/11 版使用 wxWidgets 3.3 的深色模式，此功能仍屬實驗性質，尚未在實機 Windows 上測試。
5. **Tab 與縮排寬度預設改為 4 個字元**（原為 8），設定位於「工具 > 選項 > 編輯」。已自行設定過的值維持不變。
6. **問題修正**
   - 以引號開頭的區塊註解（Python 的 `"""`）會讓後續幾行被誤判為字串。
   - Linux 上按 <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>0</kbd>（全部展開）沒有作用，反而輸入了 `)`。
   - Markdown：行內程式碼結尾若是反斜線（例如 `C:\dir\`），會讓後面的內容全部被當成程式碼顯示。
   - XML/HTML：在同一行開始又結束的標籤之後，後續各行都被誤判為仍在標籤內，導致註解無法辨識，撇號（例如 `notification's`）還會讓後面的內容全被當成字串。此問題源自 wxMEdit。

## wxDEdit 1.0 新功能

1. **程式碼摺疊**：支援 C/C++、Java、Shell、DOS 批次檔、UEFI Shell（`.nsh`）、Tera Term 巨集（`.ttl`）與 Procomm Plus ASPECT（`.was`）。摺疊規則定義在語法檔中（見下表），不必修改程式即可為其他語言加上摺疊。
2. **單字自動補齊**：以目前檔案中的單字與該語法的關鍵字為候選，輸入 3 個字元後自動跳出候選列表。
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
| `FoldIndent=Yes` | 依縮排決定區塊（Python）：下一行程式碼縮排較深時，該行即為區塊開頭 |

其他選項（2.1）：`LineCommentWholeWord=Yes` 使行註解的起始字串必須是完整的字才算註解（OPL 的 `REM`）。

## 單字自動補齊

候選列表的字詞來源依序為：

1. 目前檔案與其他開啟中檔案裡的單字（由英數字或 `_` 組成、長度 3 到 64 的單字）；
2. 目前語法的關鍵字；
3. 使用者字典中的字詞。

輸入的字元數達到設定值時會自動跳出候選列表（可用「編輯 > 輸入時自動補齊」開關），也可隨時按 <kbd>Ctrl</kbd>+<kbd>Enter</kbd> 叫出。

**使用者字典**為 UTF-8 文字檔，每行一個單字或片語，以 `#` 開頭的行為註解。字詞中可包含 `.`、`(` 等其他字元，例如 `scriptThread.appendTextToConsole`。

| 檔案 | 適用範圍 |
| --- | --- |
| `common.dic` | 所有檔案 |
| `<語法>.dic` | 單一語法的檔案，依語法檔命名：`syntax_python.syn` 對應 `python.dic`，其他如 `javascript.dic`、`minicom.dic`、`cpp.dic`… |

「編輯 > 編輯自動補齊字典」可建立並開啟「所有檔案」或「目前語法」的字典，存檔後即生效。`.dic` 檔會套用「自動補齊字典」語法，以不同顏色標示註解。字典放在設定資料夾的 `dict/` 子資料夾中（Linux 為 `~/.wxdedit/dict/`；Windows 為 `wxdedit.exe` 旁或 `%APPDATA%\wxdedit\` 中的 `dict\`）。執行檔旁 `dict/` 資料夾中的字典也會一併讀取。

## 鍵盤快速鍵

wxDEdit 新增的快速鍵：

| 快速鍵 | 功能 |
| --- | --- |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>C</kbd> | 切換游標所在處的摺疊（「檢視」選單） |
| <kbd>Alt</kbd>+<kbd>0</kbd> | 全部摺疊（「檢視」選單） |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>0</kbd> | 全部展開（「檢視」選單） |
| <kbd>Ctrl</kbd>+<kbd>Enter</kbd> | 補齊字詞（「編輯」選單） |
| <kbd>Ctrl</kbd>+<kbd>Space</kbd> | 補齊字詞（可能會被輸入法佔用） |
| <kbd>Shift</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd> | 顯示右邊界線（「檢視」選單） |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>T</kbd> | 在檔案所在目錄開啟終端機（「檔案」選單） |
| <kbd>Ctrl</kbd>+點擊 | 新增或移除插入點（文字模式） |
| <kbd>Esc</kbd> | 回到單一插入點 |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd> | 比較檔案（「工具」選單） |

在補齊候選列表中，以 <kbd>↑</kbd> <kbd>↓</kbd> <kbd>PgUp</kbd> <kbd>PgDn</kbd> 選擇，<kbd>Enter</kbd> 或 <kbd>Tab</kbd> 確認，<kbd>Esc</kbd> 取消。

承襲自 wxMEdit 的快速鍵請參考 [Keyboard shortcuts change in wxMEdit 3.2](https://github.com/wxMEdit/wxMEdit/wiki/Keyboard-shortcuts-change-in-wxMEdit-3.2)。

## 免安裝版

所有免安裝版都把 `syntax/` 與 `locale/` 放在執行檔旁邊，不需要安裝。

| 檔案 | 內容 | 執行需求 |
| --- | --- | --- |
| `wxdedit-2.1-linux-x86_64.tar.xz` | 靜態連結 ICU、wxWidgets、libstdc++ 的 `wxdedit` | x86-64 Linux，需有 GTK 3，且 glibc 版本不低於編譯機器 |
| `wxdedit-2.1-linux-aarch64.tar.xz` | 同上，64 位元 ARM 版 | arm64（aarch64）Linux，需有 GTK 3 與 glibc 2.38 以上，例如 Debian 13、Mobian、Ubuntu 24.04、Raspberry Pi OS（64 位元） |
| `wxdedit-2.1-windows-x86_64.zip` | 靜態連結 ICU、wxWidgets、libcurl 與 C++ runtime 的 `wxdedit.exe` | 64 位元 Windows，只使用系統內建的 DLL |

在 Windows 上，若 `wxdedit.exe` 所在資料夾可寫入，設定會存成同一資料夾中的 `wxdedit.cfg`，整個資料夾可直接放進隨身碟帶著走。

## 從原始碼編譯

### Linux 免安裝版

```sh
sudo apt install build-essential autoconf automake libtool pkg-config \
     libgtk-3-dev libcurl4-openssl-dev libboost-dev gettext curl
./build-static.sh
```

腳本會下載 ICU 與 wxWidgets 並編譯成靜態函式庫，再以它們編譯 wxDEdit，最後產生免安裝資料夾與 `.tar.xz` 壓縮檔。可用的環境變數：`WORK`（工作目錄，預設為 `~/wxdedit-build`）與 `JOBS`（平行編譯數，預設為 `nproc`）。

### Linux arm64 免安裝版（在 x86-64 上交叉編譯）

```sh
sudo dpkg --add-architecture arm64
# 僅 Ubuntu：在 apt 來源加入 http://ports.ubuntu.com/ubuntu-ports/，並標上 "Architectures: arm64"
#（原有來源則標上 "Architectures: amd64 i386"）；Debian 的套件庫本身就包含所有架構
sudo apt update
sudo apt install --no-install-recommends g++-aarch64-linux-gnu qemu-user-static
./make-sysroot.sh                                     # DEBARCH=arm64, SYSROOT=~/sysroot-arm64
HOST=aarch64-linux-gnu SYSROOT=~/sysroot-arm64 \
    ICU_NATIVE_BUILD=~/wxdedit-build/icu/source ./build-static.sh
```

`make-sysroot.sh` 會下載 arm64 的 GTK 3、libcurl 開發套件及其相依套件，解開到 sysroot 目錄，但不會安裝到系統（若用 apt 安裝 `libgtk-3-dev:arm64`，主機的 python3 會被換成 arm64 版）。接著由 `build-static.sh` 交叉編譯 ICU、wxWidgets 與 wxDEdit；`ICU_NATIVE_BUILD` 是原生編譯的 ICU 目錄（先不設定 `HOST` 執行一次 `./build-static.sh` 即可取得）。編譯結果可在 x86-64 上以 `qemu-user-static` 試跑。

### Windows 免安裝版（在 Linux 上交叉編譯）

```sh
sudo apt install build-essential mingw-w64 g++-mingw-w64-x86-64-posix \
     gcc-mingw-w64-x86-64-posix libboost-dev gettext curl zip
sudo update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix
sudo update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix
./build-windows.sh
```

腳本以 MinGW-w64 交叉編譯 ICU、wxWidgets 3.3（MSW，深色模式所需）、libcurl（Schannel TLS）與 wxDEdit，最後產生免安裝資料夾與 `.zip` 壓縮檔。可用 `ICU_NATIVE_BUILD` 指定一份已編好、相同版本的原生 ICU 編譯目錄（例如 `~/wxdedit-build/icu/source`），省去重新編譯的時間。安裝 `wine64` 後即可在 Linux 上試跑編譯結果。

### 以 autotools 一般編譯

```sh
./configure
make
sudo make install
```

### 原始碼文件

原始碼的主要部分（語法引擎、文字緩衝區、編輯元件、搜尋、比較視窗、主視窗）附有英文與正體中文的 Doxygen 註解。在原始碼目錄執行 `doxygen`，即可在 `doc/api/html/index.html` 產生 API 文件。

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
- 啟用 Unicode 的 wxWidgets 2.8/3.0/3.2/3.3（深色介面需 3.3）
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

- **wxDEdit 2.1**：新增 Psion SIBO／EPOC（Series 3、Series 5/5mx、Revo、netBook、Oregon Scientific OsariS…）與 Symbian 的 OPL (Open Programming Language) 語法高亮度與摺疊：支援 `.opl`、`.tpl`、`.oph`、`.oxh` 檔；指令與函式取自 [OpoLua](https://github.com/inseven/opolua) 編譯器，常數取自 `CONST.OPH`；`PROC`/`ENDP`、`IF`/`ENDIF`、`WHILE`/`ENDWH`、`DO`/`UNTIL`、`VECTOR`/`ENDV` 與 `APP`/`ENDA` 區塊可摺疊。原始碼的主要部分加上了英文與正體中文的 Doxygen 註解（`Doxyfile`）。
- **wxDEdit 2.0.1**：修正在 Linux 上從 LibreOffice（以及其他回應剪貼簿較慢的程式）貼上時當掉的問題。
- **wxDEdit 2.0**：見 [wxDEdit 2.0 新功能](#wxdedit-20-新功能)。
- **wxDEdit 1.2**：見 [wxDEdit 1.2 新功能](#wxdedit-12-新功能)。
- **wxDEdit 1.1**：見 [wxDEdit 1.1 新功能](#wxdedit-11-新功能)。
- **wxDEdit 1.0**：見 [wxDEdit 1.0 新功能](#wxdedit-10-新功能)。

wxDEdit 以 wxMEdit 3.2 為基礎。wxMEdit 與 MadEdit 的修改紀錄請見 [ChangeLog](ChangeLog)。

## 授權條款與 AI 輔助開發聲明

wxDEdit 與 wxMEdit、MadEdit 相同，以 [GNU 通用公眾授權條款第 3 版](LICENSE)（或依您的選擇，任何更新的版本）釋出。

### AI 輔助開發說明
本編輯器中的部份程式碼與技術文件係透過 AI 工具輔助生成 (Vibe Coding)，並由專案作者進行審查、架構整合與人工修改調整。

## 作者

| 姓名 | 角色 |
| --- | --- |
| Denir Li | wxDEdit 作者 |
| JiaYanwei &lt;wxmedit@gmail.com&gt; | wxMEdit 維護者 |
| jerome KASPER &lt;neon.king.fr@gmail.com&gt; | wxMEdit 維護者 |
| Alston Chen &lt;madedit@gmail.com&gt; | MadEdit 作者 |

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
