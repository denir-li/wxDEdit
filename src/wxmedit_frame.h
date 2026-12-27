///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4 expandtab
// Name:        wxmedit_frame.h
// Description: Main Frame of wxMEdit
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxmedit_frame.h
 * @brief The main window: menus, toolbar, status bar, the notebook of
 *        editors (tabs) and the Find in Files results.
 *        主視窗：選單、工具列、狀態列、編輯器分頁（notebook）以及
 *        「在檔案中尋找」的結果。
 *
 * Every menu item has an OnXXX handler (the command) and most have an
 * OnUpdateUI_XXX handler that enables / checks it for the active editor
 * (g_active_wxmedit).
 * 每個選單項目都有一個 OnXXX 處理函式（執行命令），大多數還有 OnUpdateUI_XXX
 * 處理函式，依作用中的編輯器（g_active_wxmedit）啟用或勾選該項目。
 */
#ifndef _WXMEDIT_FRAME_H_
#define _WXMEDIT_FRAME_H_

#include "wxm/def.h"
#include "xm/encoding/encoding_def.h"
#include "wxm/recent_list.h"
#include "wxm/status_bar.h"
#include "wxm/utils.h"
#include "wxm/edit/inframe.h"

#ifdef _MSC_VER
# pragma warning( push )
# pragma warning( disable : 4996 )
#endif
// disable 4996 {
# include <wx/wxprec.h>

#ifdef __BORLANDC__
# pragma hdrstop
#endif
#ifndef WX_PRECOMP
# include <wx/wx.h>
# include <wx/menu.h>
# include <wx/toolbar.h>
# include <wx/statusbr.h>
# include <wx/frame.h>
# include <wx/fileconf.h>
# include <wx/hashset.h>
# include <wx/imaglist.h>
# include <wx/event.h>
#endif
#include <wx/docview.h>
#include <wx/treectrl.h>
#include <wx/aui/aui.h>
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#include <map>
#include <list>

#undef MadEditFrame_STYLE
#define MadEditFrame_STYLE wxCAPTION | wxRESIZE_BORDER | wxSYSTEM_MENU | wxMINIMIZE_BOX | wxMAXIMIZE_BOX | wxCLOSE_BOX

class wxMadAuiNotebook;
class wxAuiNotebookEvent;
class MadEdit;

// Events sent by the update checker thread. 更新檢查執行緒送出的事件。
BEGIN_DECLARE_EVENT_TYPES()
    DECLARE_LOCAL_EVENT_TYPE( wxmEVT_RESULT_AUTOCHECKUPDATES, wxNewEventType() )
    DECLARE_LOCAL_EVENT_TYPE( wxmEVT_RESULT_MANUALCHECKUPDATES, wxNewEventType() )
END_DECLARE_EVENT_TYPES()

/// The main window of wxDEdit. wxDEdit 的主視窗。
class MadEditFrame : public wxFrame
{
private:
    DECLARE_EVENT_TABLE()

    /// Position and size of the window when it is not maximized (saved in the config).
    /// 視窗未最大化時的位置與大小（儲存於設定檔）。
    wxRect m_nml_rect;
public:
    MadEditFrame( wxWindow *parent, wxWindowID id = 1, const wxString &title = wxT("wxDEdit"),
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxDefaultSize,
        long style = MadEditFrame_STYLE);
    virtual ~MadEditFrame();
public:
        wxMenuBar *WxMenuBar1;
        wxToolBar *WxToolBar1;
        wxm::WXMStatusBar m_wxmstatusbar;

public:
    enum {
        ID_WXTOOLBAR1 = 1005,
        ID_WXSTATUSBAR1 = 1003,

        ID_NOTEBOOK, // for wxAuiNotebook m_Notebook
        ID_OUTPUTNOTEBOOK,
        ID_FINDINFILESRESULTS,

        ID_DUMMY_VALUE_ //Dont Delete this DummyValue
    }; //End of Enum

public:
    /// The tabs; every page is a wxm::InFrameWXMEdit. 分頁；每一頁都是一個 wxm::InFrameWXMEdit。
    wxMadAuiNotebook *m_Notebook;
    /// Counter for the names of new files ("NoName1", ...). 新檔案名稱的計數器（"NoName1" 等）。
    int           m_NewFileCount;
    wxConfigBase  *m_Config;
    wxImageList   *m_ImageList;
    wxFileHistory *m_RecentFiles;
	wxm::wxRecentList *m_RecentEncodings;
	wxm::wxRecentList *m_RecentFonts;

    /// Layout of the notebook and the bottom panel (Find in Files results). 管理分頁區與下方面板（在檔案中尋找結果）的版面。
    wxAuiManager m_AuiManager; // wxAUI
    wxAuiNotebook *m_InfoNotebook; //
    wxTreeCtrl *m_FindInFilesResults;

    // ---- Update UI handlers: enable / check menu items and toolbar buttons ----
    // ---- Update UI 處理函式：啟用／勾選選單項目與工具列按鈕 ----
    void OnUpdateUI_MenuFile_CheckCount(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuFile_CheckNamed(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuFileRecentFiles(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuEditUndo(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEditRedo(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEdit_CheckSelection(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEdit_CheckSelSize(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEditCopy(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEditPaste(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEditPasteOvr(wxUpdateUIEvent& event);
    void OnUpdateUI_Menu_CheckSize(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEditDeleteLine(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEditInsertTabChar(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEditInsertDateTime(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuEditToggleBookmark(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEditBookmarkExist(wxUpdateUIEvent& event);

    void OnUpdateUI_Menu_CheckTextFile(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuEditCopyAsHexString(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuEdit_InsertEnumeration(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuEdit_Column(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuIndent(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuComment(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuSearchGoTo(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuSearchGoToBrace(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuViewEncoding(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewSyntax(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewFontName(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewFontSize(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewSetFont(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewFixedWidthMode(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewTabColumn(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewLineSpacing(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewNoWrap(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewWrapByWindow(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewWrapByColumn(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewDisplayBookmark(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewDisplayLineNumber(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewShowEndOfLine(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewShowTabChar(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewShowSpaceChar(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewMarkActiveLine(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewShowRightMargin(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewMarkBracePair(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewTextMode(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewColumnMode(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuViewHexMode(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuToolsByteOrderMark(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuToolsNewLineChar(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuToolsInsertNewLineChar(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuToolsConvertNL(wxUpdateUIEvent& event);
    void OnUpdateUI_MenuToolsConvertEncoding(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuWindow_CheckCount(wxUpdateUIEvent& event);

    void OnUpdateUI_MenuHelp_CheckUpdates(wxUpdateUIEvent& event);

    // ---- File menu ---- 檔案選單
    void OnFileNew(wxCommandEvent& event);
    void OnFileOpen(wxCommandEvent& event);
    void OnFileSave(wxCommandEvent& event);
    void OnFileSaveAs(wxCommandEvent& event);
    void OnFileSaveAll(wxCommandEvent& event);
    void OnFileReload(wxCommandEvent& event);
    void OnFileClose(wxCommandEvent& event);
    void OnFileCloseByPath(wxCommandEvent& event);
    void OnFileCloseAll(wxCommandEvent& event);
    void OnFileCloseAllButThis(wxCommandEvent& event);
    void OnFileCloseAllToTheLeft(wxCommandEvent& event);
    void OnFileCloseAllToTheRight(wxCommandEvent& event);
    void OnFileCopyFullPath(wxCommandEvent& event);
    void OnFileCopyFilename(wxCommandEvent& event);
    void OnFileCopyFileDir(wxCommandEvent& event);
    void OnFilePageSetup(wxCommandEvent& event);
    void OnFilePrintPreview(wxCommandEvent& event);
    void OnFilePrint(wxCommandEvent& event);
    void OnFileRecentFile(wxCommandEvent& event);
    void OnFileExit(wxCommandEvent& event);

    // ---- Edit menu ---- 編輯選單
    void OnEditUndo(wxCommandEvent& event);
    void OnEditRedo(wxCommandEvent& event);
    void OnEditCut(wxCommandEvent& event);
    void OnEditCopy(wxCommandEvent& event);
    void OnEditPaste(wxCommandEvent& event);
    void OnEditPasteOvr(wxCommandEvent& event);
    void OnEditDelete(wxCommandEvent& event);
    void OnEditCutLine(wxCommandEvent& event);
    void OnEditDeleteLine(wxCommandEvent& event);
    void OnEditSelectAll(wxCommandEvent& event);
    void OnEditInsertTabChar(wxCommandEvent& event);
    void OnEditInsertDateTime(wxCommandEvent& event);

    void OnEditSortAscending(wxCommandEvent& event);
    void OnEditSortDescending(wxCommandEvent& event);
    void OnEditSortAscendingCase(wxCommandEvent& event);
    void OnEditSortDescendingCase(wxCommandEvent& event);
    void OnEditSortByOptions(wxCommandEvent& event);
    void OnEditSortOptions(wxCommandEvent& event);

    void OnEditCopyAsHexString(wxCommandEvent& event);
    void OnEditCopyAsHexStringWithSpace(wxCommandEvent& event);
    void OnEditIncIndent(wxCommandEvent& event);
    void OnEditDecIndent(wxCommandEvent& event);
    void OnEditComment(wxCommandEvent& event);
    void OnEditUncomment(wxCommandEvent& event);
    void OnEditWordWrapToNewLine(wxCommandEvent& event);
    void OnEditNewLineToWordWrap(wxCommandEvent& event);
    void OnEditToUpperCase(wxCommandEvent& event);
    void OnEditToLowerCase(wxCommandEvent& event);
    void OnEditInvertCase(wxCommandEvent& event);
    void OnEditToHalfWidth(wxCommandEvent& event);
    void OnEditToHalfWidthByOptions(wxCommandEvent& event);
    void OnEditToFullWidth(wxCommandEvent& event);
    void OnEditToFullWidthByOptions(wxCommandEvent& event);
    void OnEditTabToSpace(wxCommandEvent& event);
    void OnEditSpaceToTab(wxCommandEvent& event);
    /// (wxDEdit) Open a terminal in the folder of the current file. （wxDEdit）在目前檔案所在目錄開啟終端機。
    void OnFileOpenTerminal(wxCommandEvent& event);
    void OnUpdateUI_MenuFileOpenTerminal(wxUpdateUIEvent& event);
    /// (wxDEdit) Convert indentation spaces to tabs. （wxDEdit）將縮排空白轉成 Tab。
    void OnEditIndentSpacesToTabs(wxCommandEvent& event);
    void OnEditTrimTrailingSpaces(wxCommandEvent& event);
    void OnEditInsertEnumeration(wxCommandEvent& event);
    void OnEditColumnAlign(wxCommandEvent& event);
    void OnEditColumnPaste(wxCommandEvent& event);

    // ---- Search menu ---- 搜尋選單
    void OnSearchFind(wxCommandEvent& event);
    void OnSearchFindNext(wxCommandEvent& event);
    void OnSearchFindPrevious(wxCommandEvent& event);
    void OnSearchReplace(wxCommandEvent& event);
    void OnSearchFindInFiles(wxCommandEvent& event);
    void OnSearchShowFindInFilesResults(wxCommandEvent& event);
    void OnSearchGoToLine(wxCommandEvent& event);
    void OnSearchGoToPosition(wxCommandEvent& event);
    void OnSearchGoToLeftBrace(wxCommandEvent& event);
    void OnSearchGoToRightBrace(wxCommandEvent& event);

    void OnSearchToggleBookmark(wxCommandEvent& event);
    void OnSearchGotoNextBookmark(wxCommandEvent& event);
    void OnSearchGotoPreviousBookmark(wxCommandEvent& event);
    void OnSearchClearAllBookmarks(wxCommandEvent& event);

    // ---- View menu ---- 檢視選單
    void OnViewEncoding(wxCommandEvent& event);
    void OnViewRecentEncoding(wxCommandEvent& event);
    void OnViewSyntax(wxCommandEvent& event);
    void OnViewFontName(wxCommandEvent& event);
    void OnViewRecentFont(wxCommandEvent& event);
    void OnViewFontSize(wxCommandEvent& event);
    void OnViewSetFont(wxCommandEvent& event);
    void OnViewFixedWidthMode(wxCommandEvent& event);
    void OnViewTabColumn(wxCommandEvent& event);
    void OnViewLineSpacing(wxCommandEvent& event);
    void OnViewNoWrap(wxCommandEvent& event);
    void OnViewWrapByWindow(wxCommandEvent& event);
    void OnViewWrapByColumn(wxCommandEvent& event);
    void OnViewDisplayBookmark(wxCommandEvent& event);
    void OnViewDisplayLineNumber(wxCommandEvent& event);
    /// (wxDEdit) Folding, word completion and dictionaries. （wxDEdit）摺疊、單字自動完成與字典。
    void OnViewToggleFold(wxCommandEvent& event);
    void OnEditCompleteWord(wxCommandEvent& event);
    void OnEditAutoCompletion(wxCommandEvent& event);
    void OnUpdateUI_MenuEditAutoCompletion(wxUpdateUIEvent& event);
    void OnEditCompletionDictionary(wxCommandEvent& event);
    void OnViewFoldAll(wxCommandEvent& event);
    void OnViewUnfoldAll(wxCommandEvent& event);
    void OnViewShowEndOfLine(wxCommandEvent& event);
    void OnViewShowTabChar(wxCommandEvent& event);
    void OnViewShowSpaceChar(wxCommandEvent& event);
    void OnViewMarkActiveLine(wxCommandEvent& event);
    void OnViewShowRightMargin(wxCommandEvent& event);
    void OnViewMarkBracePair(wxCommandEvent& event);
    void OnViewTextMode(wxCommandEvent& event);
    void OnViewColumnMode(wxCommandEvent& event);
    void OnViewHexMode(wxCommandEvent& event);

    // ---- Tools menu ---- 工具選單
    void OnToolsOptions(wxCommandEvent& event);
    void OnToolsHighlighting(wxCommandEvent& event);
#ifdef __WXMSW__
    void OnToolsFileAssociation(wxCommandEvent& event);
#endif
    void OnToolsPurgeHistories(wxCommandEvent& event);
    void OnToolsToggleBOM(wxCommandEvent& event);
    void OnToolsConvertToDOS(wxCommandEvent& event);
    void OnToolsConvertToMAC(wxCommandEvent& event);
    void OnToolsConvertToUNIX(wxCommandEvent& event);
    void OnToolsInsertDOS(wxCommandEvent& event);
    void OnToolsInsertMAC(wxCommandEvent& event);
    void OnToolsInsertUNIX(wxCommandEvent& event);
    void OnToolsConvertEncoding(wxCommandEvent& event);
    void OnToolsSimp2TradChinese(wxCommandEvent& event);
    void OnToolsTrad2SimpChinese(wxCommandEvent& event);
    void OnToolsKanji2TradChinese(wxCommandEvent& event);
    void OnToolsKanji2SimpChinese(wxCommandEvent& event);
    void OnToolsChinese2Kanji(wxCommandEvent& event);
    void OnToolsSimp2TradClipboard(wxCommandEvent& event);
    void OnToolsTrad2SimpClipboard(wxCommandEvent& event);
    void OnToolsKanji2TradClipboard(wxCommandEvent& event);
    void OnToolsKanji2SimpClipboard(wxCommandEvent& event);
    void OnToolsChinese2KanjiClipboard(wxCommandEvent& event);
    void OnToolsWordCount(wxCommandEvent& event);
    /// (wxDEdit) File compare and patches (see dialog/wxm_compare_frame.h). （wxDEdit）檔案比較與 patch（參見 dialog/wxm_compare_frame.h）。
    void OnToolsCompareFiles(wxCommandEvent& event);
    void OnToolsApplyPatch(wxCommandEvent& event);
    void OnToolsViewPatch(wxCommandEvent& event);

    // ---- Window and Help menus ---- 視窗與說明選單
    void OnWindowToggleWindow(wxCommandEvent& event);
    void OnWindowPreviousWindow(wxCommandEvent& event);
    void OnWindowNextWindow(wxCommandEvent& event);

    void OnHelpCheckUpdates(wxCommandEvent& event);
    void OnHelpAbout(wxCommandEvent& event);

    void OnSize(wxSizeEvent& event);
private:
    /// （中文：防止 CloseFile() 與 OnNotebookPageClosing() 重入。）
    bool m_PageClosing; // prevent from reentry of CloseFile(), OnNotebookPageClosing()

    typedef std::map<xm::EncodingGroupID, wxMenu*> EncGrps;
    /// Encoding submenus by group. 依群組區分的編碼子選單。
    EncGrps m_encgrps;

public:
    int OpenedFileCount();
    // if filename is empty, open a new file
    /**
     * @brief Open a file in a new tab (or activate its tab if already open).
     *        在新分頁中開啟檔案（若已開啟則切換到該分頁）。
     *
     * An empty @p filename creates a new document. @p bmklns restores bookmarks.
     * @p filename 為空字串時建立新文件；@p bmklns 用來還原書籤。
     */
    void OpenFile(const wxString &filename, bool mustExist, const LineNumberList& bmklns=LineNumberList());
    /// Close a tab (asks to save first). 關閉分頁（會先詢問是否存檔）。
    void CloseFile(int pageId);
    void CloseAllFiles(bool force);
    /// Keys of the frame (shortcuts not handled by the editor). 主視窗的按鍵（編輯器未處理的快速鍵）。
    void MadEditFrameKeyDown(wxKeyEvent& event);
    void SetPageFocus(int pageId);
    wxm::InFrameWXMEdit* GetEditByFileName(const wxString &filename, int &id);
    /// Rebuild the menu shortcuts after the key bindings changed. 快速鍵綁定變更後重建選單快速鍵。
    void ResetAcceleratorTable();

protected:
    void MadEditFrameClose(wxCloseEvent& event);
    void EncodingGroupMenuAppend(ssize_t idx, const wxString& text, size_t rsv_cnt);
    size_t ReserveEncodingGrupMenus();
    /// Build the View > Encoding menu, grouped by script. 建立依文字系統分組的「檢視 > 編碼」選單。
    void InitEncodingMenus();
    /// Build the menus, toolbar, status bar and notebook. 建立選單、工具列、狀態列與分頁區。
    void CreateGUIControls();

    void OnNotebookPageChanging(wxAuiNotebookEvent& event);
    /// Another tab was selected: update g_active_wxmedit, the title and the status bar.
    /// 切換到另一個分頁：更新 g_active_wxmedit、標題與狀態列。
    void OnNotebookPageChanged(wxAuiNotebookEvent& event);
    void OnNotebookPageClosing(wxAuiNotebookEvent& event);
    void OnNotebookPageClosed(bool bZeroPage=false);//wxAuiNotebookEvent& event); //wxAUI doesn't support this event
	void OnNotebookTabRightUp(wxAuiNotebookEvent& event);

    void OnSizeStatusBar(wxSizeEvent &evt);
    //void OnChar(wxKeyEvent& evt);
    /// The window was activated: check whether the active file changed on disk.
    /// 視窗被啟用：檢查目前的檔案在磁碟上是否被修改。
    void OnActivate(wxActivateEvent &evt);

    void OnResultAutoCheckUpdates(wxEvent &evt);
    void OnResultManualCheckUpdates(wxEvent &evt);

    /// Ask to save a modified file; false if the user cancels. 詢問是否儲存已修改的檔案；使用者取消時傳回 false。
    bool QueryCloseFile(int idx);
    bool QueryCloseAllFiles();

    wxString GetMenuKey(const wxString &menu, const wxString &defaultkey);

    void OnInfoNotebookSize(wxSizeEvent &evt);
    void OnFindInFilesResultsDClick(wxMouseEvent& event);

#ifdef __WXMSW__
    WXLRESULT MSWWindowProc(WXUINT message, WXWPARAM wParam, WXLPARAM lParam);
#endif

public:
    /// Find in Files results tree. 「在檔案中尋找」的結果樹。
    void ResetFindInFilesResults();
    void AddItemToFindInFilesResults(const wxString &text, size_t index, const wxString &filename, int pageid, const wxFileOffset &begpos, wxFileOffset &endpos);

    void PurgeRecentFiles();
    void PurgeRecentFonts();
    void PurgeRecentEncodings();
    wxRect GetNormalRect();
};

/// The notebook of editors, with helpers to list the pages in tab order.
/// 編輯器的分頁區，並提供依分頁順序列出各頁的輔助函式。
class wxMadAuiNotebook : public wxAuiNotebook
{
public:
    wxMadAuiNotebook() : wxAuiNotebook() {}

    wxMadAuiNotebook(wxWindow* parent,
        wxWindowID id = wxID_ANY,
        const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxDefaultSize,
        long style = wxAUI_NB_DEFAULT_STYLE)
        : wxAuiNotebook(parent, id, pos, size, style)
    {
    }

    virtual ~wxMadAuiNotebook() {}

    struct PageData
    {
        int x, y, idx;
        wxm::InFrameWXMEdit* wxmedit;
        int pageid;
        PageData() {}
        PageData(int xx, int yy, int ii, wxm::InFrameWXMEdit* mm, int pgid)
            : x(xx), y(yy), idx(ii), wxmedit(mm), pageid(pgid)
        {}
    };

    std::list<PageData> GetPagesList();

    /// Open files and their bookmarks, saved at exit to reopen them next time.
    /// 已開啟的檔案及其書籤；結束時儲存，下次啟動時重新開啟。
    size_t GetFilesListForReload(wxm::FileList& filelist);

    struct FunctorA
    {
        wxm::InFrameWXMEdit* wxmedit;
        bool operator()(PageData &pd)
        {
            return wxmedit == pd.wxmedit;
        }
    };

    void AdvanceSelection(bool bForward);
    void ConnectMouseClick();

protected:
    void OnMouseClick(wxMouseEvent &evt);
};

/// The main window. 主視窗。
extern MadEditFrame *g_MainFrame;
/// A second instance passed its command line (files to open). 第二個執行個體傳來它的命令列（要開啟的檔案）。
extern void OnReceiveMessage(const wchar_t *msg, size_t size);

/// Tab index of an editor (-1 if not found). 編輯器所在的分頁索引（找不到時為 -1）。
inline int GetIdByEdit(wxWindow* edit)
{
    return g_MainFrame->m_Notebook->GetPageIndex(edit);
}

#endif // _WXMEDIT_FRAME_H_
