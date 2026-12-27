///////////////////////////////////////////////////////////////////////////////
// Name:        wxmedit/wxmedit_command.h
// Description: Define the Edit Commands and KeyBindings
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxmedit_command.h
 * @brief Edit commands (ecXXX), menu ids and key bindings.
 *        編輯命令（ecXXX）、選單編號與快速鍵綁定。
 *
 * A key press is looked up in MadKeyBindings: it gives either an edit
 * command handled by MadEdit::ProcessCommand(), or a menu id handled by
 * the main window. The bindings are saved in the [KeyBindings] section of
 * the configuration, as "Ctrl-S= *menuSave" lines ('*' = the shortcut
 * shown in the menu).
 * 按鍵會在 MadKeyBindings 中查詢：結果可能是由 MadEdit::ProcessCommand()
 * 處理的編輯命令，或由主視窗處理的選單編號。綁定儲存在設定檔的
 * [KeyBindings] 區段，格式如 "Ctrl-S= *menuSave"（'*' 表示顯示在選單上的快速鍵）。
 */
#ifndef _WXMEDIT_COMMAND_H_
#define _WXMEDIT_COMMAND_H_

#include "../xm/cxx11.h"

#ifdef _MSC_VER
# pragma warning( push )
# pragma warning( disable : 4996 )
#endif
// disable 4996 {
#include <wx/wxprec.h>

#ifdef __BORLANDC__
# pragma hdrstop
#endif

#ifndef WX_PRECOMP
// Include your minimal set of headers here, or wx.h
# include <wx/wx.h>
# include <wx/accel.h>
#endif
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#include <boost/unordered_map.hpp>
#include <boost/unordered_set.hpp>
using boost::unordered_map;
using boost::unordered_set;

#include <vector>
#include <list>
using std::vector;
using std::list;

/**
 * @brief Edit commands. Values 0x20..0x10FFFF are characters to insert;
 *        the commands start at 0x800000 (caret movement) and above.
 *        編輯命令。0x20..0x10FFFF 的值代表要插入的字元；
 *        命令從 0x800000（插入點移動）開始往上編號。
 *
 * ecSelXXX = ecXXX with the selection extended. ecSelXXX 表示執行 ecXXX 並延伸選取範圍。
 */
enum //MadEditCommand
{
    ecNone = 0,

    /*== UCS4 Range ==*/
    ecCharFirst = 0x0020, ecCharLast = 0x10FFFF,

    /*== Caret Movement Commands ==*/
    ecCaretCommandFirst = 0x800000,

    ecLeft, ecRight, ecUp, ecDown,
    ecBeginLine, ecEndLine,
    ecBeginDoc, ecEndDoc,
    ecPrevPage, ecNextPage,
    ecPrevWord, ecNextWord,

    ecLeftBrace, ecRightBrace,

    ecCaretCommandLast,

    /*== Caret Movement & Selection Commands ==*/
    ecSelCommandFirst,

    ecSelLeft, ecSelRight, ecSelUp, ecSelDown,
    ecSelBeginLine, ecSelEndLine,
    ecSelBeginDoc, ecSelEndDoc,
    ecSelPrevPage, ecSelNextPage,
    ecSelPrevWord, ecSelNextWord,

    ecSelLeftBrace, ecSelRightBrace,

    ecSelCommandLast,
    /*============================================*/

    ecSelectAll,

    ecScrollLineUp, ecScrollLineDown,
    ecScrollPageUp, ecScrollPageDown,
    ecScrollLeft, ecScrollRight,

    ecReturn, ecReturnNoIndent,
    ecTab,
    ecInsertTabChar, // useful when set InsertSpacesIsteadOfTab=true but want to insert a actual Tab char
    ecDelete,
    ecBackSpace,

    ecDelPrevWord, ecDelNextWord,

    ecCutLine,
    ecDeleteLine,

    ecUndo, ecRedo,
    ecCut, ecCopy, ecPaste, ecPasteOvr,

    ecToggleInsertMode,
    ecTextMode, ecColumnMode, ecHexMode,

    ecNoWrap, ecWrapByWindow, ecWrapByColumn,

    ecToggleWindow, // default: Ctrl-Tab

    ecIncreaseIndent, ecDecreaseIndent,
    ecComment, ecUncomment,

    ecToUpperCase, ecToLowerCase, ecInvertCase,
    ecToHalfWidth, ecToFullWidth,
    ecInsertDateTime,

    ecMouseNotify // just a notification for MouseEvent
};

/// Menu ids shared with standard wxWidgets ids (others are in wxmedit_frame.h).
/// 與 wxWidgets 標準編號共用的選單編號（其他編號在 wxmedit_frame.h 中）。
enum { // menu id
    menuNew = wxID_NEW,
    menuOpen = wxID_OPEN,
    menuSave = wxID_SAVE,
    menuSaveAs = wxID_SAVEAS,
    menuClose = wxID_CLOSE,
    menuCloseAll = wxID_CLOSE_ALL,
    menuPageSetup = wxID_PRINT_SETUP,
    menuPrintPreview = wxID_PREVIEW,
    menuPrint = wxID_PRINT,
    menuExit = wxID_EXIT,
    menuUndo = wxID_UNDO,
    menuRedo = wxID_REDO,
    menuCut = wxID_CUT,
    menuCopy = wxID_COPY,
    menuPaste = wxID_PASTE,
    menuDelete = wxID_DELETE,
    menuSelectAll = wxID_SELECTALL,
    menuFind = wxID_FIND,
    menuReplace = wxID_REPLACE,
    menuAbout = wxID_ABOUT,

    // file
    menuSaveAll = 1100,
    menuCloseByPath,
    menuCloseMore,
    menuCloseAllButThis,
    menuCloseAllToTheLeft,
    menuCloseAllToTheRight,
    menuOpenTerminal,
    menuCopyFilePath,
    menuCopyFullPath,
    menuCopyFilename,
    menuCopyFileDir,
    menuReload,
    menuRecentFiles,

    // edit
    menuPasteOvr,
    menuCutLine,
    menuDeleteLine,
    menuInsertTabChar,
    menuInsertDateTime,
    menuToggleBookmark,
    menuGotoNextBookmark,
    menuGotoPreviousBookmark,
    menuClearAllBookmarks,
    menuColumn,
    menuColumnAlign,
    menuColumnPaste,
    menuSort,
    menuSortAscending,
    menuSortDescending,
    menuSortAscendingCase,
    menuSortDescendingCase,
    menuSortByOptions,
    menuSortOptions,
    menuAdvanced,
    menuCopyAsHexString,
    menuCopyAsHexStringWithSpace,
    menuIncreaseIndent,
    menuDecreaseIndent,
    menuComment,
    menuUncomment,
    menuWordWrapToNewLine,
    menuNewLineToWordWrap,
    menuToUpperCase,
    menuToLowerCase,
    menuInvertCase,
    menuToHalfWidth,
    menuToHalfWidthByOptions,
    menuToFullWidth,
    menuToFullWidthByOptions,
    menuTabToSpace,
    menuSpaceToTab,
    menuIndentSpacesToTabs,
    menuTrimTrailingSpaces,
    menuInsertEnumeration,

    // search
    menuFindNext,
    menuFindPrevious,
    menuFindInFiles,
    menuShowFindInFilesResults,
    menuGoToLine,
    menuGoToPosition,
    menuLeftBrace,
    menuRightBrace,

    // view
    menuEncoding,
    menuAllEncodings,
    menuEncodingGroup1,
    menuEncodingGroup99 = menuEncodingGroup1 + 98,

    menuEncoding1,
    menuEncoding99 = menuEncoding1 + 98,

    menuRecentEncoding1,
    menuRecentEncoding9 = menuRecentEncoding1 + 8,

    menuSyntax,
    menuSyntax1,
    menuSyntax199 = menuSyntax1 + 198,

    menuFontName,
    menuFontName1,
    menuFontName999 = menuFontName1 + 998,

    menuFont0, //[@]
    menuFont1, //[ABCDE]
    menuFont2, //[FGHIJ]
    menuFont3, //[KLMNO]
    menuFont4, //[PQRST]
    menuFont5, //[UVWXYZ]
    menuFont6, //[Other]

    menuRecentFonts,
    menuRecentFont1,
    menuRecentFont9 = menuRecentFont1 + 8,

    menuFontSize,
    menuFontSize1,
    menuFontSize99 = menuFontSize1 + 98,

    menuSetFont,
    menuFixedWidthMode,

    menuTabColumn,
    menuTabColumn1,
    menuTabColumn16 = menuTabColumn1 + 15,

    menuLineSpacing,
    menuLineSpacing100,
    menuLineSpacing250 = menuLineSpacing100 + 30,

    menuNoWrap,
    menuWrapByWindow,
    menuWrapByColumn,
    menuDisplayBookmark,
    menuDisplayLineNumber,
    menuToggleFold,
    menuCompleteWord,
    menuAutoCompletion,
    menuEditCompletionDictionary,
    menuFoldAll,
    menuUnfoldAll,
    menuShowEndOfLine,
    menuShowTabChar,
    menuShowSpaceChar,
    menuShowRightMargin,
    menuMarkActiveLine,
    menuMarkBracePair,
    menuTextMode,
    menuColumnMode,
    menuHexMode,

    // tools
    menuOptions,
    menuHighlighting,
#ifdef __WXMSW__
    menuFileAssociation,
#endif
    menuPurgeHistories,
    menuPlugins,
    menuByteOrderMark,
    menuToggleBOM,
    menuNewLineChar,
    menuConvertToDOS,
    menuConvertToMAC,
    menuConvertToUNIX,
    menuInsertNewLineChar,
    menuInsertDOS,
    menuInsertMAC,
    menuInsertUNIX,
    menuConvertEncoding,
    menuConvertChineseChar,
    menuSimp2TradChinese,
    menuTrad2SimpChinese,
    menuKanji2TradChinese,
    menuKanji2SimpChinese,
    menuChinese2Kanji,
    menuSimp2TradClipboard,
    menuTrad2SimpClipboard,
    menuKanji2TradClipboard,
    menuKanji2SimpClipboard,
    menuChinese2KanjiClipboard,
    menuWordCount,
    menuCompareFiles,
    menuApplyPatch,
    menuViewPatch,

    // window
    menuToggleWindow,
    menuPreviousWindow,
    menuNextWindow,

    // help
    menuCheckUpdates,
};

//---------------------------------------------------------------------------

/**
 * @brief A shortcut: modifier flags (wxACCEL_ALT | wxACCEL_CTRL |
 *        wxACCEL_SHIFT) in the high word, wxKeyCode in the low word.
 *        快速鍵：高位字（high word）為修飾鍵旗標（wxACCEL_ALT | wxACCEL_CTRL |
 *        wxACCEL_SHIFT），低位字（low word）為 wxKeyCode。
 */
typedef int MadEditShortcut;
typedef int MadEditCommand;

typedef unordered_map<MadEditShortcut, wxString> MadCommandTextMap;
typedef unordered_map<wxString, MadEditCommand, wxStringHash> MadTextCommandMap;

typedef unordered_map<int, MadEditCommand> MadMenuCommandMap;

/// Default shortcuts changed in a version: (old key, command) -> (version, new key).
/// 某版本中變更的預設快速鍵：（舊按鍵, 命令）→（版本, 新按鍵）。
typedef unordered_map<std::pair<MadEditShortcut, MadEditCommand>, std::pair<std::string, MadEditShortcut>> WXMChangedShortcutMap;

//---------------------------------------------------------------------------

typedef unordered_set<MadEditShortcut> MadShortcutSet;

/**
 * @brief The shortcuts of one menu item and/or edit command.
 *        一個選單項目和（或）編輯命令的所有快速鍵。
 *
 * firstsc is the shortcut shown in the menu; the others are in shortcuts.
 * firstsc 是顯示在選單上的快速鍵，其餘的放在 shortcuts。
 */
struct MadKeyBinding
{
    int             menuid;
    MadEditCommand  editcmd;

    MadEditShortcut firstsc;
    MadShortcutSet  shortcuts; // the rest shortcuts

    MadKeyBinding(): menuid(0), editcmd(0), firstsc(0) {}

    void Add(int mid, MadEditCommand cmd, MadEditShortcut sc)
    {
        if(mid!=0) menuid=mid;
        if(cmd!=0) editcmd=cmd;
        if(firstsc==0) firstsc=sc;
        else shortcuts.insert(sc);
    }
    /// Make @p sc the shown shortcut (the old one stays as an extra one). 將 @p sc 設為顯示用的快速鍵（舊的保留為額外快速鍵）。
    void AddFirst(int mid, MadEditCommand cmd, MadEditShortcut sc)
    {
        if(mid!=0) menuid=mid;
        if(cmd!=0) editcmd=cmd;
        if(firstsc==0) firstsc=sc;
        else if(firstsc!=sc)
        {
            shortcuts.insert(firstsc);
            firstsc=sc;
        }
    }

    void RemoveShortcut(MadEditShortcut sc)
    {
        if(firstsc!=0)
        {
            if(firstsc==sc)
            {
                if(shortcuts.begin() != shortcuts.end())
                {
                    firstsc = *shortcuts.begin();
                    shortcuts.erase(shortcuts.begin());
                }
                else
                {
                    firstsc = 0;
                }
            }
            else
            {
                shortcuts.erase(sc);
            }
        }
    }

    bool HasShortcut(MadEditShortcut sc)
    {
        return (sc==firstsc) || (shortcuts.find(sc)!=shortcuts.end()) ;
    }
};

typedef list<MadKeyBinding*> MadKeyBindingList;

// menuid or editcmd or shortcut => MadKeyBinding*
typedef unordered_map<int, MadKeyBinding*> MadKeyBindingMap;

//---------------------------------------------------------------------------

/// Make a shortcut; Ctrl+Alt with a printable key becomes Alt+Shift, so typing with AltGr is not taken as a shortcut.
/// 產生快速鍵；Ctrl+Alt 加可列印按鍵會改成 Alt+Shift，避免用 AltGr 輸入的字元被當成快速鍵。
MadEditShortcut AdjustedShortcut(int flags, int keyCode);

inline MadEditShortcut Shortcut(int flags, int keyCode)
{
    return (flags<<16) | keyCode;
}

/// "Ctrl-Shift-F" <-> shortcut value. "Ctrl-Shift-F" 字串與快速鍵值互相轉換。
MadEditShortcut StringToShortcut(const wxString &text);
wxString ShortcutToString(MadEditShortcut shortcut);

//---------------------------------------------------------------------------

class wxConfigBase;

/**
 * @brief All key bindings of the application, with lookup by menu id, by
 *        edit command and by shortcut.
 *        應用程式的所有快速鍵綁定，可依選單編號、編輯命令或快速鍵查詢。
 *
 * The static maps translate commands and menu ids to and from their names
 * ("ecLeft", "menuSave") used in the configuration file.
 * 靜態對照表負責命令與選單編號和其名稱（設定檔中使用的 "ecLeft"、"menuSave"）
 * 之間的轉換。
 */
class MadKeyBindings
{
private:
    // editcommand
    static MadCommandTextMap* ms_CommandTextMap;
    static MadTextCommandMap* ms_TextCommandMap;
    // menuid
    static MadCommandTextMap* ms_MenuIdTextMap;
    static MadTextCommandMap* ms_TextMenuIdMap;
    static MadMenuCommandMap* ms_MenuIdCommandMap;

    static WXMChangedShortcutMap* ms_ChangedShortcuts;
    static WXMChangedShortcutMap* ms_ChangedMenuAccels;

    MadKeyBindingList* m_KeyBindings;
    MadKeyBindingMap* m_MenuIdMap;
    MadKeyBindingMap* m_EditCommandMap;
    MadKeyBindingMap* m_ShortcutMap;

public:
    static void InitCommandTextMap();
    static void FreeCommandTextMap();

    static wxString CommandToText(MadEditCommand cmd);
    static wxString MenuIdToText(int menuid);
    static int TextToMenuId(const wxString &text);

    static void AddMenuTextCommand(int menuid, const wxString &text, MadEditCommand cmd);
    static MadEditCommand GetCommandFromMenuId(int menuid);

public:
    MadKeyBindings();
    ~MadKeyBindings();

    /// Add the built-in shortcuts; @p overwrite replaces existing ones. 加入內建快速鍵；@p overwrite 為 true 時取代已存在的設定。
    void AddDefaultBindings(bool overwrite);
    /// Bind @p shortcut to a menu item (and its edit command, if any). 將 @p shortcut 綁定到選單項目（以及其對應的編輯命令，若有）。
    void Add(MadEditShortcut shortcut, bool first, int menuid, bool overwrite)
    {
        MadKeyBindingMap::iterator scit = m_ShortcutMap->find(shortcut);
        if(scit == m_ShortcutMap->end())
        {
            overwrite=true;
        }
        else if(overwrite)
        {
            //remove old corelation
            scit->second->RemoveShortcut(shortcut);
        }
        if(overwrite)
        {
            MadKeyBinding *kb;
            MadKeyBindingMap::iterator mit = m_MenuIdMap->find(menuid);
            if(mit != m_MenuIdMap->end())
            {
                kb = mit->second;
            }
            else
            {
                kb = new MadKeyBinding;
                m_KeyBindings->push_back(kb);
            }

            MadEditCommand cmd = GetCommandFromMenuId(menuid);
            if(first) kb->AddFirst(menuid, cmd, shortcut);
            else      kb->Add(menuid, cmd, shortcut);

            m_MenuIdMap->insert(MadKeyBindingMap::value_type(menuid, kb));
            if(cmd!=0) m_EditCommandMap->insert(MadKeyBindingMap::value_type(cmd, kb));
            m_ShortcutMap->insert(MadKeyBindingMap::value_type(shortcut, kb));
        }
    }
    /// Bind @p shortcut to an edit command. 將 @p shortcut 綁定到編輯命令。
    void Add(MadEditShortcut shortcut, MadEditCommand cmd, bool overwrite, bool first = false)
    {
        MadKeyBindingMap::iterator scit = m_ShortcutMap->find(shortcut);
        if(scit == m_ShortcutMap->end())
        {
            overwrite=true;
        }
        else if(overwrite)
        {
            //remove old corelation
            scit->second->RemoveShortcut(shortcut);
        }
        if(overwrite)
        {
            MadKeyBinding *kb=nullptr;
            MadKeyBindingMap::iterator ecit = m_EditCommandMap->find(cmd);
            if(ecit != m_EditCommandMap->end())
            {
                kb = ecit->second;
            }
            else
            {
                kb = new MadKeyBinding;
                m_KeyBindings->push_back(kb);
            }

            if(first) kb->AddFirst(0, cmd, shortcut);
            else      kb->Add(0, cmd, shortcut);
            m_EditCommandMap->insert(MadKeyBindingMap::value_type(cmd, kb));
            m_ShortcutMap->insert(MadKeyBindingMap::value_type(shortcut, kb));
        }
    }

    void RemoveByCommand(MadEditCommand cmd); // remove all keys of cmd
    void RemoveByMenuId(int menuid); // remove all keys of menuid

    /// The shown shortcut of a menu item (by its menu name). 依選單名稱取得選單項目顯示的快速鍵。
    wxString GetKeyByMenuText(const wxString &text);
    bool KeyIsAssigned(const wxString &key);
    void GetKeys(int menuid, MadEditCommand editcmd, wxArrayString &keys);

    // for menuid only
    // 只處理選單編號：建立 wxAcceleratorTable 的項目
    void BuildAccelEntries(bool includeFirstSC, vector<wxAcceleratorEntry> &entries);

    bool IsEmpty()
    {
        return m_KeyBindings->empty();
    }

    /// Edit command bound to a key, ecNone if none. 按鍵綁定的編輯命令；沒有時傳回 ecNone。
    MadEditCommand FindCommand(int flags, int keyCode)
    {
        return FindCommand(Shortcut(flags, keyCode));
    }
    MadEditCommand FindCommand(MadEditShortcut shortcut)
    {
        MadKeyBindingMap::iterator scit = m_ShortcutMap->find(shortcut);
        if(scit != m_ShortcutMap->end())
        {
            return scit->second->editcmd;
        }
        return ecNone;
    }
    // menu id bound to the shortcut, 0 if none
    int FindMenuId(int flags, int keyCode)
    {
        MadKeyBindingMap::iterator scit = m_ShortcutMap->find(Shortcut(flags, keyCode));
        if(scit != m_ShortcutMap->end())
        {
            return scit->second->menuid;
        }
        return 0;
    }

    // must config->SetPath() before call these functions
    // 呼叫前必須先以 config->SetPath() 切換到 [KeyBindings] 區段。
    // LoadFromConfig() 會把 @p prevVersion 之後才變更的預設快速鍵更新為新按鍵。
    void LoadFromConfig(wxConfigBase* config, const wxString& prevVersion);
    void SaveToConfig(wxConfigBase* config);
};

#endif

