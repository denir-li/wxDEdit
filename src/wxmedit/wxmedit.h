///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4 expandtab
// Name:        wxmedit/wxmedit.h
// Description: Main Edit Component of wxMEdit
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxmedit.h
 * @brief MadEdit, the editing control of wxDEdit.
 *        MadEdit：wxDEdit 的編輯元件。
 *
 * MadEdit is a wxWindow that draws text itself (it doesn't use a native text
 * control). It has three modes: text, column (block selection) and hex.
 * The code is split over several files:
 *  - wxmedit.cpp: painting, caret, mouse and keyboard, folding,
 *    auto-completion, multiple insertion points, clipboard;
 *  - wxmedit_basic.cpp: settings, loading and saving, selection, undo;
 *  - wxmedit_advanced.cpp: Edit / Tools functions (indent, comment, case,
 *    sort, encoding conversion, word count...).
 *
 * MadEdit 是一個自行繪製文字的 wxWindow（不使用平台原生的文字元件），
 * 有三種模式：文字、欄（區塊選取）與十六進位。程式碼分散在幾個檔案中：
 *  - wxmedit.cpp：繪製、插入點、滑鼠與鍵盤、摺疊、自動完成、多重插入點、剪貼簿；
 *  - wxmedit_basic.cpp：設定、載入與存檔、選取、復原；
 *  - wxmedit_advanced.cpp：編輯／工具功能（縮排、註解、大小寫、排序、
 *    編碼轉換、字數統計等）。
 *
 * Positions: a position is a byte offset in the file (wxFileOffset); a row
 * is a display row (a wrapped line has several); a line is a text line.
 * 位置：position 是檔案中的位元組位移（wxFileOffset）；row 是顯示列
 * （自動換行的一行會有多列）；line 是文字行。
 */
#ifndef _WXMEDIT_H_
#define _WXMEDIT_H_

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
#endif
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

// How the caret and the selection are inverted: 0 = wxDC::Blit(wxINVERT),
// 1 = InvertRect member, 2 = manual pixel inversion (wxGTK3 with wx 3.2).
// 插入點與選取範圍的反相方式：0 = wxDC::Blit(wxINVERT)，1 = InvertRect 成員函式，
// 2 = 手動反相像素（wx 3.2 的 wxGTK3）。
#ifndef FIXINVERT
# ifdef __WXMSW__
#  define FIXINVERT 0
# elif defined(__WXGTK3__) && wxMAJOR_VERSION == 3 && wxMINOR_VERSION == 2
#  define FIXINVERT 2
# else
#  define FIXINVERT 1
# endif
#endif

#include "wxm_lines.h"
#include "wxmedit_command.h"
#include "../xm/encoding/encoding.h"
#include "wxm_syntax.h"
#include "wxm_undo.h"

#include <wx/confbase.h>

#include <unicode/brkiter.h>
using U_ICU_NAMESPACE::BreakIterator;

#include <boost/shared_ptr.hpp>
#include <string>
#include <algorithm>

enum { ID_VSCROLLBAR=19876, ID_HSCROLLBAR };

class MadEdit;
class WXMAutoCompletePopup;

namespace wxm
{
    /// Result of Tools > Word Count. 「工具 > 字數統計」的結果。
    struct WordCountData
    {
        size_t bytes;
		size_t words;
		size_t chars;
		size_t spaces;
		size_t controls;
		size_t fullwidths;
		size_t ambws;
		size_t lines;
        wxArrayString detail;

        WordCountData()
            : bytes(0), words(0), chars(0), spaces(0)
            , controls(0), fullwidths(0), ambws(0), lines(0)
        {}
    };
} // namespace wxm

//==============================================================================
// A Manager of FontWidth Buffer
//==============================================================================
/**
 * @brief Cache of character widths per font, saved to disk.
 *        依字型快取字元寬度，並儲存到磁碟。
 *
 * Measuring every char with the DC is slow, so the widths are kept in 17
 * tables of 65536 entries, one per Unicode plane (index = code point >> 16),
 * and saved in the data directory; a loaded table is verified on first use.
 * 用 DC 逐字量測寬度很慢，因此把寬度保存在 17 個各有 65536 項的表格中，
 * 每個 Unicode 平面一個（索引 = 字碼 >> 16），並存到資料目錄；
 * 從檔案載入的表格在第一次使用時會先驗證。
 */
class FontWidthManager
{
public:
    struct FontWidthBuffer
    {
        wchar_t fontname[128];
        int fontsize;
        wxUint16 *widths;

        FontWidthBuffer() {}
        FontWidthBuffer(const wxString &fn, int fs, wxUint16 *ws)
            :fontsize(fs), widths(ws)
        {
            size_t count=fn.Length();
            if(count>127) count=127;
            memcpy(fontname, fn.wc_str(), count*sizeof(wchar_t));
            memset(fontname+count, 0, (128-count)*sizeof(wchar_t));
        }
    };

    static int MaxCount;
    static wxString DataDir;
    typedef list<FontWidthBuffer> FontWidthBuffers;
    static vector<FontWidthBuffers> FontWidthBuffersVector; //0~16

    typedef pair<wxUint16 *, bool> VerifiedFlag;
    static list<VerifiedFlag> VerifiedFlagList; // indicate FontWidthBuffer is verified or not

private:
    static bool VerifyFontWidths(wxUint16 *widths, const wxString &fontname, int fontsize, wxWindow *win);
    static void ClearBuffer_1_16(const wxString &fontname, int fontsize); //clear FontWidthBuffersVector[1~16] with the same name,size
    static bool LoadFromFile(const wxString &filename, FontWidthBuffers &fwbuffers, bool verify);

public:
    static void Init(const wxString &datadir); // where to load data file
    static wxUint16 *GetFontWidths(int index, const wxString &fontname, int fontsize, wxWindow *win);
    static void Save(); // save all FontWidthBuffer to file in datadir
    static void FreeMem();
};

//==================================================
/// No wrap, wrap at the window width, or wrap at a column. 不換行、依視窗寬度換行，或在指定欄位換行。
enum MadWordWrapMode
{ wwmNoWrap, wwmWrapByWindow, wwmWrapByColumn };

/// Text mode, column mode (rectangular selection), hex mode. 文字模式、欄模式（矩形選取）、十六進位模式。
enum MadEditMode
{ emTextMode, emColumnMode, emHexMode };

/// Caret shape. 插入點的形狀。
enum MadCaretType
{ ctVerticalLine, ctHorizontalLine, ctBlock };

/// Chinese conversion done together with an encoding conversion. 與編碼轉換一併進行的中文轉換。
enum MadConvertEncodingFlag
{
  cefNone,
  cefSC2TC, // Simplified Chinese  ==> Traditional Chinese
  cefTC2SC, // Traditional Chinese ==> Simplified Chinese
  cefJK2TC, // Japanese Kanji      ==> Traditional Chinese
  cefJK2SC, // Japanese Kanji      ==> Simplified Chinese
  cefC2JK   // Trad&Simp Chinese   ==> Japanese Kanji
};

// flags for SortLines
typedef int MadSortFlags;
enum
{ sfAscending=0, sfDescending=1, sfCaseSensitive=2, sfRemoveDuplicate=4, sfNumericSort=8 };

//==================================================

class MadMouseMotionTimer;

struct WXMCharIterator;

/**
 * @brief A position in the document, with everything needed to draw the
 *        caret there quickly (line iterator, row, x position).
 *        文件中的一個位置，並附帶快速繪製插入點所需的所有資訊
 *        （行迭代器、列、x 位置）。
 */
struct MadCaretPos
{
    wxFileOffset pos;     // position of whole file
    int rowid;            // row-id. of whole file

    wxFileOffset linepos; // position of this line
    MadLineIterator iter; // line iterator
    int lineid;           // id. of iterator in m_Lines->m_LineList
    int subrowid;         // sub row-id. in this line

    int xpos;
    int extraspaces;      // in ColumnMode ,use it when caret beyond EndOfLine/Row

    // begin must be m_Lines->m_LineList.begin()
    void Reset(const MadLineIterator & begin)
    {
        iter = begin;
        pos = iter->m_RowIndices.front().m_Start;
        linepos = pos;

        rowid = 0;
        lineid = 0;
        subrowid = 0;

        xpos = 0;
        extraspaces = 0;
    }

    void AssignWith(const WXMCharIterator& cit);
};

/// Base of the char / byte iterators used by the searchers. 搜尋器使用的字元／位元組迭代器的基底。
struct WXMCharIterator
{
    wxFileOffset    pos;
    MadLineIterator lit;
    wxFileOffset    linepos;

    WXMCharIterator() {}
    WXMCharIterator(const MadCaretPos& cp)
        :pos(cp.pos), lit(cp.iter), linepos(cp.linepos)
    {}
};

struct UCIterator;


#define MadEditSuperClass wxWindow //wxScrolledWindow//wxPanel//wxControl//

namespace wxm
{
    struct MouseCapturer;
    struct TextSearcher;
    struct HexSearcher;

    /// Where an editor writes its settings (the global config, or nothing for dialogs).
    /// 編輯器寫入其設定的地方（全域設定檔；對話盒中的編輯器則不寫入）。
    struct ConfigWriter
    {
        void Record(const wxString& key, bool val) { return Record(key, (long)val); }
        void Record(const wxString& key, int val) { return Record(key, (long)val); }

        virtual void Record(const wxString& key, long val) = 0;
        virtual void Record(const wxString& key, double val) = 0;
        virtual void Record(const wxString& key, const wxString& val) = 0;

        virtual void SetConfig(wxConfigBase* cfg) = 0;
        virtual ~ConfigWriter() {}
    };
}

/**
 * @brief The editing control.
 *        編輯元件。
 *
 * Subclasses: wxm::InFrameWXMEdit (main window tabs),
 * wxm::SingleLineWXMEdit (find / replace boxes), HexPrintingWXMEdit.
 * 子類別：wxm::InFrameWXMEdit（主視窗分頁）、wxm::SingleLineWXMEdit
 * （尋找／取代輸入框）、HexPrintingWXMEdit。
 */
class MadEdit: public MadEditSuperClass
{
    DECLARE_EVENT_TABLE()
public:
    /// Key bindings shared by all editors. 所有編輯器共用的快速鍵綁定。
    static MadKeyBindings ms_KeyBindings;

private:
    friend class MadSyntax;
    friend struct xm::Encoding;
    friend class MadLines;
    friend class MadMouseMotionTimer;
    friend struct wxm::WXMSearcher;
    friend struct wxm::TextSearcher;
    friend struct wxm::HexSearcher;
    friend struct wxm::InFrameWXMEdit;

    static int      ms_Count; // the count of MadEdit

    wxScrollBar     *m_VScrollBar, *m_HScrollBar;
    int             m_VSBWidth, m_VSBHeight, m_HSBWidth, m_HSBHeight;
protected:
    int             m_ClientWidth, m_ClientHeight; // client size exclude scrollbar

    wxConfigBase    *m_Config;

    MadLines        *m_Lines;
private:
    MadSyntax       *m_Syntax;
    xm::Encoding *m_Encoding;

    MadUndoBuffer   *m_UndoBuffer;
    /// Undo entry at the last save (the document is unmodified when the undo position is back there).
    /// 上次存檔時的復原項目（復原位置回到這裡時，文件即視為未修改）。
    MadUndo         *m_SavePoint;
    /// Also record caret movements in the undo list. 是否也將插入點移動記錄到復原清單中。
    bool            m_RecordCaretMovements;

    /// Buffers for MadSyntax::NextWord(). 供 MadSyntax::NextWord() 使用的緩衝區。
    ucs4_t          *m_WordBuffer;
    int             *m_WidthBuffer;
    wchar_t         *m_WCWordBuffer;
    int             *m_WCWidthBuffer;

    /// Double buffering: the text is painted into m_ClientBitmap; m_MarkBitmap adds the selection.
    /// 雙緩衝：文字先畫到 m_ClientBitmap；m_MarkBitmap 再加上選取範圍。
    wxBitmap        *m_ClientBitmap, *m_MarkBitmap;
    int             m_LastPaintBitmap;// 0:client, 1:mark

    /// Shapes of the symbols for spaces, tabs, newlines and the end of file. 空白、Tab、換行與檔案結尾符號的形狀。
    std::vector<wxPoint> m_space_points;
public:
    std::vector<wxPoint> m_cr_points, m_lf_points, m_crlf_points, m_eof_points;

protected:
    /// The (main) caret. （主要的）插入點。
    MadCaretPos     m_CaretPos;

    // multiple insertion points (Ctrl+click, text mode): the other carets,
    // as file positions; typing, Backspace, Delete, Enter, Tab and Paste apply
    // to all of them, any other command goes back to a single caret
    // 多重插入點（Ctrl+點擊，文字模式）：其他插入點以檔案位置記錄；輸入文字、
    // Backspace、Delete、Enter、Tab 與貼上會套用到所有插入點，其他命令則回到單一插入點
    std::vector<wxFileOffset> m_ExtraCarets;
    bool            m_MultiCaretEditing;    // DeleteInsertData called by MultiCaretApply
    bool            m_CtrlClickPending;     // Ctrl+left button down: add a caret at button up
    wxFileOffset    m_CtrlClickOldCaret;
private:
    /// Chars and widths of the caret row (to move the caret without decoding again).
    /// 插入點所在列的字元與寬度（移動插入點時不必重新解碼）。
    xm::UCQueue      m_ActiveRowUChars;  // ucs4 char cache of active row
    vector<int>     m_ActiveRowWidths;  // width cache of active row
    int             m_CaretRowUCharPos; // ucs4 char pos of active row
    int             m_LastCaretXPos;    // when move caret up/down, use this to calc the nearest xpos

    // generally m_ValidPos==TopRow, but sometimes not
    // m_ValidPos 是一個已知行號、列號與位置的行，用來加速依列或位置尋找行；
    // 通常等於最上方顯示的列，但並非總是如此
    MadLineIterator m_ValidPos_iter;    // line iterator
    int             m_ValidPos_lineid;  // line-id. of iterator
    int             m_ValidPos_rowid;   // row-id. of iter
    wxFileOffset    m_ValidPos_pos;     // position of line in whole file
    int             m_UpdateValidPos;   // ==0: no update; <0 update always; >0 update if newpos<oldpos

protected:
    bool            m_Selection;

private:
    /// The two ends of the selection; m_SelectionBegin/End point to the first/last of them.
    /// 選取範圍的兩端；m_SelectionBegin／End 分別指向其中較前／較後的一端。
    MadCaretPos     m_SelectionPos1, m_SelectionPos2;
    MadCaretPos     *m_SelectionBegin, *m_SelectionEnd;

    int             m_SelFirstRow, m_SelLastRow;        // for repaint
    int             m_SelLeftXPos, m_SelRightXPos;      // for ColumnMode

public:
    int GetSpaceCharFontWidth()
    {
        return m_TextFontSpaceCharWidth;
    }

    int GetTabMaxCharFontWidth()
    {
        return m_TabColumns * GetSpaceCharFontWidth();
    }

    int CalcTabWidth(int rowwidth, int xpos)
    {
        const int tabwidth = GetTabMaxCharFontWidth();
        const int normalwidth = tabwidth - (xpos % tabwidth);
        const int fitwidth = std::max(rowwidth - xpos, GetSpaceCharFontWidth());
        return std::min(normalwidth, fitwidth);
    }

    int GetUCharTextFontWidth(ucs4_t uc, int rowwidth, int nowxpos)
    {
        return (uc == 0x09)? CalcTabWidth(rowwidth, nowxpos) : GetUCharWidth(uc);
    }

private:
    wxFont          *m_TextFont; // readonly, set it at SetTextFont()
    int             m_TextFontHeight;
    int             m_TextFontAveCharWidth;
    int             m_TextFontSpaceCharWidth;
protected:
    int             m_TextFontMaxDigitWidth;

    wxFont          *m_HexFont; // readonly, set it at SetHexFont()
private:
    int             m_HexFontHeight;
    int             m_HexFontMaxDigitWidth;

    wxUint16        *m_TextFontWidths[17], *m_HexFontWidths[17];

protected:
    wxm::ConfigWriter* m_cfg_writer;
private:

    /// Every char gets the same width (like a terminal). 每個字元使用相同寬度（類似終端機）。
    bool            m_FixedWidthMode;

protected:
    bool            m_RepaintAll;
private:
    bool            m_RepaintSelection;


    MadEditMode     m_EditMode;
    int             m_MaxColumnRowWidth;

protected:
    bool            m_DoRecountLineWidth;
private:
    int             m_OldWidth, m_OldHeight;

    bool            m_Modified;
    time_t          m_ModificationTime;
    bool            m_ReadOnly;

    /// First visible row (text and hex modes keep their own). 最上方可見的列（文字與十六進位模式各自記錄）。
    int             m_TopRow, m_TextTopRow, m_HexTopRow;
protected:
    int             m_DrawingXPos;
private:

    int             m_CompleteRowCount;
    int             m_VisibleRowCount;
    int             m_PageRowCount;

protected:
    int             m_RowHeight;
private:
    long            m_LineSpacing;
    long            m_MaxColumns;

protected:
    int             m_LeftMarginWidth;
    int             m_RightMarginWidth;

private:
    // for OnSize()
    int             m_MaxWidth, m_MaxHeight;

    const wxm::NewLineChar* m_newline;
    const wxm::NewLineChar* m_newline_for_insert;

    /// Lines longer than this (in bytes) are split while loading. 超過此長度（位元組）的行在載入時會被切開。
    long            m_MaxLineLength;
    bool            m_HasTab;
    long            m_TabColumns;
    long            m_IndentColumns;
    bool            m_InsertSpacesInsteadOfTab;
    bool            m_WantTab;

    bool            m_AutoIndent;

protected:
    bool            m_ShowEndOfLine, m_ShowSpaceChar, m_ShowTabChar;
    /// (wxDEdit) A vertical line at m_RightMarginColumn. （wxDEdit）在 m_RightMarginColumn 處畫一條垂直線。
    bool            m_ShowRightMargin;      // vertical line at m_RightMarginColumn (like gedit)
    long            m_RightMarginColumn;
private:
    bool            m_MarkActiveLine;
    bool            m_MarkBracePair;

    bool            m_InsertMode;
    MadCaretType    m_CaretType;

    bool            m_MouseLeftDown, m_MouseLeftDoubleClick;
    int             m_DoubleClickX, m_DoubleClickY;
    bool            m_MouseAtHexTextArea;

    MadMouseMotionTimer *m_MouseMotionTimer;

    /// Copy the text selected with the mouse (X11 style). 以滑鼠選取的文字自動複製（X11 風格）。
    bool            m_MouseSelectToCopy;
    bool            m_MouseSelectToCopyWithCtrlKey; // enable or disable when pressing Ctrl key
    bool            m_MiddleMouseToPaste;

    wxBitmap        *m_HexDigitBitmap;
    wxDC            *m_HexDigitDC;    // temp dc, must set it on OnPaint()
protected:
    bool            m_CaretAtHexArea;
private:
    bool            m_CaretAtHalfByte;
    int             m_HexRowCount;
protected:
    /// Hex mode: the file position of every visible row. 十六進位模式：每個可見列的檔案位置。
    vector<wxFileOffset> m_HexRowIndex;     // HexMode row index
private:
    int             m_TextAreaXPos;         // in HexMode, the xpos of caret in TextArea
    int             m_LastTextAreaXPos;     // for Up,Down,PageUp,PageDown...

    // if brace_rowid < 0 indicate the brace is invalid
    // 配對括號的位置；brace_rowid < 0 表示括號無效
    int             m_LeftBrace_rowid, m_RightBrace_rowid;
    BracePairIndex  m_LeftBrace, m_RightBrace;

    /// Auto-complete pairs: the right char was inserted at m_AutoCompletePos and
    /// typing it there just moves over it.
    /// 自動補全成對字元：右字元已插入在 m_AutoCompletePos，在該處輸入它時只會跳過它。
    bool            m_AutoCompletePair;
    ucs4_t          m_AutoCompleteRightChar;
    wxFileOffset    m_AutoCompletePos;

    bool            m_LoadingFile;
    bool            m_Painted;

    // speed-up flags for FindInFiles
    bool            m_UseDefaultSyntax;
    bool            m_SearchWholeWord;

    wxMilliClock_t m_lastDoubleClick;

    wxm::MouseCapturer* m_mouse_capturer;

    bool m_mouse_in_window;

    UErrorCode m_word_bi_status;
    /// ICU word break iterator (double click, Ctrl+Left/Right). ICU 單字斷詞迭代器（雙擊、Ctrl+左/右）。
    boost::shared_ptr<BreakIterator> m_word_bi;

protected:

    // GetLineByXXX() will get the wanted line from the nearest position(begin of lines, end of lines, or m_ValidPos)
    // IN:  rowid in whole file
    // OUT: lit of wanted line
    // OUT: rowid of the line
    // OUT: pos of the line
    // return: lineid of the line
    /// （中文說明：從最近的已知位置——文件開頭、結尾或 m_ValidPos——找出指定的行，
    /// 分別依「列」、「位置」或「行號」尋找。）
    int GetLineByRow(/*OUT*/ MadLineIterator &lit, /*OUT*/ wxFileOffset &pos, /*IN_OUT*/ int &rowid);
    // IN:  pos in whole file
    // OUT: lit of wanted line
    // OUT: rowid of the line
    // OUT: pos of the line
    // return: lineid of the line
    int GetLineByPos(/*OUT*/ MadLineIterator &lit, /*IN_OUT*/ wxFileOffset &pos, /*OUT*/ int &rowid);
    // IN:  lineid in whole file
    // OUT: lit of wanted line
    // OUT: pos of the line
    // return: rowid of the line
    int GetLineByLine(/*OUT*/ MadLineIterator &lit, /*OUT*/ wxFileOffset &pos, /*IN*/ int lineid);

    // IN: caretPos.iter linepos subrowid ; not used: pos lineid rowid
    // UPDATE:caretPos.xpos extraspaces and ucharQueue widthArray ucharPos
    /// （中文：依 iter、linepos、subrowid 更新 x 位置與該列的字元快取。）
    void UpdateCaret(MadCaretPos &caretPos,
                     xm::UCQueue &ucharQueue, vector<int> &widthArray,
                     int &ucharPos);

    // IN: caretPos.pos
    // UPDATE: caretPos.all and ucharQueue widthArray ucharPos
    /// （中文：依 pos 更新插入點的所有欄位。）
    void UpdateCaretByPos(MadCaretPos &caretPos,
                          xm::UCQueue &ucharQueue, vector<int> &widthArray,
                          int &ucharPos);

    // caretPos.pos linepos must be begin of row
    // IN: caretPos.iter subrowid ; not used: lineid rowid
    // UPDATE:caretPos.xpos pos linepos extraspaces and ucharQueue widthArray ucharPos
    /// （中文：在列中找出最接近 @p xPos 的字元位置。）
    void UpdateCaretByXPos(int xPos, MadCaretPos &caretPos,
                           xm::UCQueue &ucharQueue, vector<int> &widthArray,
                           int &ucharPos);

    // update the two SelectionPos by their .pos
    void UpdateSelectionPos();

    /// Draw a run of chars with their widths, clipped to [minleft, maxright]. 繪製一串字元（依各自寬度），並裁切到 [minleft, maxright]。
    void PaintText(wxDC *dc, int x, int y, const ucs4_t *text, const int *width, int count, int minleft, int maxright);
    /// Draw the right margin line. 繪製右邊界線。
    void PaintRightMargin(wxDC *dc, const wxRect &rect, int leftpos, int minleft, int maxright);

    // multiple insertion points
    // 多重插入點：一次刪除／插入的操作
    struct MultiCaretOp
    {
        wxFileOffset pos;      // where to delete/insert
        wxFileOffset delsize;  // bytes to delete at pos
        std::vector<ucs4_t> ins; // text to insert at pos
        MultiCaretOp(): pos(0), delsize(0) {}
    };
    /// Draw the extra carets. 繪製額外的插入點。
    void PaintExtraCarets(wxDC *dc);
    /// Run a command at all carets; false if the command is not one of them (back to one caret).
    /// 在所有插入點執行命令；若不是支援的命令則傳回 false（回到單一插入點）。
    bool MultiCaretProcessCommand(MadEditCommand command);
    /// All carets sorted, without duplicates; @p mainidx is the main caret. 排序且去除重複的所有插入點；@p mainidx 為主插入點。
    std::vector<wxFileOffset> MultiCaretSortedCarets(size_t &mainidx);
    /// Apply the operations from the last caret to the first (one Undo step), then move the carets.
    /// 從最後一個插入點往前套用各操作（一個復原步驟），再移動各插入點。
    void MultiCaretApply(const std::vector<wxFileOffset> &carets, const std::vector<MultiCaretOp> &ops, size_t mainidx);
    void MultiCaretInsert(const std::vector< std::vector<ucs4_t> > &texts);
    void MultiCaretDelete(bool backspace);
    /// Ctrl+click: add a caret, or remove the one clicked. Ctrl+點擊：新增插入點，或移除被點到的插入點。
    void CtrlClickCaret(wxFileOffset oldpos);
    /// Draw the text rows [toprow, toprow+rowcount). 繪製文字列 [toprow, toprow+rowcount)。
    void PaintTextLines(wxDC *dc, const wxRect &rect, int toprow, int rowcount, const wxColor &bgcolor);
    /// Highlight the occurrences of the searched text in one row. 在一列中醒目標示搜尋文字的所有出現處。
    void PaintSearchHighlights(wxDC *dc, const std::vector<ucs4_t> &chars, const std::vector<int> &xs,
                               const std::vector<int> &ws, const std::vector<size_t> &segs,
                               const std::vector<std::pair<wxColor, wxFont*> > &segattrs,
                               int row_top, int text_top, int minleft, int maxright, const wxColor &textbg);

    virtual int CachedLineNumberAreaWidth() = 0;
    virtual void CacheLineNumberAreaWidth(int width) = 0;
    virtual void PaintLineNumberArea(const wxColor & bgcolor, wxDC * dc, const wxRect& rect, bool is_trailing_subrow, MadLineIterator lineiter, int lineid, int text_top) = 0;

    void PaintHexDigit(wxDC *dc, int x, int y, const ucs4_t *hexdigit, const int *width, int count);
    void PaintHexOffset(wxDC *dc, int x, int y, const ucs4_t *hexdigit, const int *width, int count);
    /// Draw the hex mode rows (offset, bytes, text). 繪製十六進位模式的各列（位移、位元組、文字）。
    void PaintHexLines(wxDC *dc, wxRect &rect, int toprow, int rowcount, bool painthead);

    int GetVisibleHexRowCount();
    void PrepareHexRowIndex(int toprow, int count);
    void UpdateTextAreaXPos();
    void ToggleHexTextArea();
    void AppearHexRow(wxFileOffset pos);
    void UpdateHexPosByXPos(int row, int xpos);

    /// Recompute the rows after a font or width change. 字型或寬度改變後重新計算各列。
    void RecountLineWidth(bool bForceRecount);
    /// Reformat all lines (syntax state, rows, folding). 重新排版所有行（語法狀態、列、摺疊）。
    void ReformatAll();

    void UpdateAppearance();
    void ResetTextModeScrollBarPos();
    virtual void UpdateScrollBarPos();

    /// Selection change: call before moving the caret, EndUpdateSelection() after.
    /// 變更選取範圍：移動插入點前呼叫 BeginUpdateSelection()，之後呼叫 EndUpdateSelection()。
    void BeginUpdateSelection();
    void EndUpdateSelection(bool bSelection);

    void SetSelection(wxFileOffset beginpos, wxFileOffset endpos, bool bCaretAtBeginPos = false);

    wxFileOffset GetColumnSelection(wxString *ws);

    // if(ws==nullptr) SelectWord only;
    // else GetWord to ws;
    void SelectWordFromCaretPos(wxString *ws);
    void SelectLineFromCaretPos(wxString *ws=nullptr);

    // return linecount
    /// Convert clipboard text to UCS-4 (newlines converted unless @p passNewLine). 將剪貼簿文字轉成 UCS-4（除非 @p passNewLine，否則轉換換行字元）。
    int TranslateText(const wxChar* pwcs, size_t count, vector<ucs4_t>& ucs, bool passNewLine);
    // return linecount
    int GetTextFromClipboard(vector<ucs4_t>& ucs);
    // return linecount
    int GetColumnDataFromClipboard(vector<ucs4_t>& ucs);

    /// Put column text on the clipboard (with a private format that keeps it rectangular).
    /// 將欄文字放到剪貼簿（附帶私有格式，以保持矩形形狀）。
    static bool PutColumnDataToClipboard(const wxString &ws, int linecount);
    static bool PutRawBytesToClipboard(const std::string& cs);

public:
    static bool PutTextToClipboard(const wxString &ws);

    // highlight all occurrences of the searching text (like gedit); shared by all editors
    // 醒目標示搜尋文字的所有出現處（類似 gedit）；所有編輯器共用
    static void SetSearchHighlight(const wxString &text, bool caseSensitive, bool wholeWord, bool regex);
    static void ClearSearchHighlight();
    static bool HasSearchHighlight();
    void RepaintAllNow() { m_RepaintAll = true; Refresh(false); }
    // ---- word auto-completion (document words + syntax keywords) ----
    // ---- 單字自動完成（文件中的單字 + 語法關鍵字）----
    static bool ms_AutoCompletion;       // auto popup while typing (all editors)
    static int  ms_ACMinChars;           // characters typed before the automatic popup
    static bool ms_ACAllDocuments;       // include the words of all open documents
    // documents whose words can be offered in other documents (editors in the main frame)
    // 單字可提供給其他文件使用的文件（主視窗中的編輯器）
    static void ACRegisterDocument(MadEdit *edit);
    static void ACUnregisterDocument(MadEdit *edit);
    // user dictionaries: <dir>/common.dic for all files, <dir>/<syntax>.dic per syntax
    // (e.g. python.dic for syntax_python.syn); UTF-8, one entry per line, '#' comments
    // 使用者字典：<dir>/common.dic 適用所有檔案，<dir>/<語法>.dic 適用特定語法
    // （例如 syntax_python.syn 用 python.dic）；UTF-8，每行一個項目，'#' 開頭為註解
    static void AddACDictionaryPath(const wxString &dir);
    static void SetACUserDictionaryPath(const wxString &dir) { ms_ACUserDictPath = dir; }
    static const wxString &GetACUserDictionaryPath() { return ms_ACUserDictPath; }
    wxString ACDictionaryName();         // dictionary name of the current syntax
    void ShowAutoCompletion() { ACUpdate(false, true); }   // manual trigger
    /// Insert the selected word / hide the popup. 插入選取的單字／隱藏彈出清單。
    void ACAccept();
    void ACHide();
    bool ACVisible();
protected:
    WXMAutoCompletePopup *m_ACPopup = nullptr;
    /// Words of this document (and the others), rebuilt when the text changed (m_ACEditStamp).
    /// 此文件（以及其他文件）的單字，文字變更時（m_ACEditStamp）重建。
    std::vector<std::pair<wxString, wxString> > m_ACWords;   // (lower-cased, original), sorted
    unsigned m_ACEditStamp = 0, m_ACIndexStamp = unsigned(-1);
    wxLongLong m_ACIndexTime = 0;
    static std::vector<MadEdit*> ms_ACDocuments;
    static std::vector<wxString> ms_ACDictPaths;
    static wxString ms_ACUserDictPath;
    static const std::vector<wxString> &ACDictionaryWords(const wxString &name);
    bool ACIsWordChar(ucs4_t uc);
    /// The word part before the caret. 插入點之前的單字部分。
    bool ACGetPrefix(std::vector<ucs4_t> &prefix, int &bytes, int &width, bool &wordAfter);
    void ACBuildIndex();
    /// Show / update / hide the popup after typing or on request. 輸入後或手動要求時，顯示／更新／隱藏彈出清單。
    void ACUpdate(bool typed, bool manual);
    void ACMove(int delta);
public:
    // ---- code folding ----
    // ---- 程式碼摺疊 ----
    // The fold values of every line come from MadLines::Reformat(); folding hides
    // the lines of a block (MadLine::m_FoldHidden) and marks its header (m_Folded).
    // 每一行的摺疊值來自 MadLines::Reformat()；摺疊時隱藏區塊中的各行
    // （MadLine::m_FoldHidden），並標記其開頭行（m_Folded）。
    /// Folding is possible: text mode, main window editor, not printing, and the syntax defines folding.
    /// 可以摺疊：文字模式、主視窗中的編輯器、未在列印，且語法定義了摺疊。
    bool FoldingAvailable();
    bool ToggleFoldAtRow(int row);     // row: absolute row id; returns true if a fold was toggled
    void ToggleFoldAtCaret();
    void FoldAll();
    void UnfoldAll();
    bool HasFolds() { return m_HasFolds; }
    virtual int FoldMarginWidth() { return 0; }
protected:
    bool m_HasFolds = false;
    bool m_FoldUpdating = false;
    /// Number of lines a fold header can hide. 摺疊開頭行可隱藏的行數。
    int  FoldRangeCount(MadLineIterator header);
    void FoldLine(MadLineIterator header, int count);
    void UnfoldLine(MadLineIterator header);
    /// Unfold the blocks that hide @p lit. 展開隱藏 @p lit 的區塊。
    void FoldEnsureLineVisible(MadLineIterator lit);
    void FoldMoveCaretOutOfHidden();
    /// After folding or an edit: recount the rows and put the caret, selection and top row back in range.
    /// 摺疊或編輯之後：重新計算列數，並讓插入點、選取範圍與最上方列回到有效範圍。
    void FoldUpdateAfterChange();
    /// Before an edit at [pos, pos+size): unfold the blocks it touches. 在 [pos, pos+size) 編輯之前：展開受影響的區塊。
    void FoldBeforeEdit(wxFileOffset pos, wxFileOffset size);
public:
    // only editors in the main frame show search highlights (not the dialogs' single-line editors)
    // 只有主視窗中的編輯器顯示搜尋醒目標示（對話盒中的單行編輯器不顯示）
    virtual bool CanShowSearchHighlight() { return false; }

    bool GetRawBytesFromClipboardDirectly(vector<char>& cs);
    void ConvertToRawBytesFromUnicodeText(vector<char>& cs, const vector<ucs4_t>& ucs);

protected:
    void GetRawBytesFromClipboard(vector<char>& cs);

    /// Leave hex mode (the lines are formatted then). 離開十六進位模式（此時才排版各行）。
    void HexModeToTextMode(MadEditMode mode);
    virtual bool ManuallyCancelHexToText() = 0;

    /// （中文：捲動使插入點出現在可見範圍內；@p middle 時置於中央。）
    void AppearCaret(bool middle = false); // make the caret showing within the client area
    void ShowCaret(bool show);
    void DisplayCaret(bool moveonly); // show caret immediately

    /// Copy blocks of the file into memory (before the file is overwritten). 將檔案中的區塊複製到記憶體（在檔案被覆寫之前）。
    void CopyFileDataToMem(xm::BlockIterator begin, xm::BlockIterator end);

    // return the line-iterator and and lineid (if it is not nullptr) by the pos
    /**
     * @brief The basic edit operation: delete @p delsize bytes at @p pos and
     *        insert @p insdata. All editing goes through here: the lines are
     *        split / joined, reformatted, and the folds are updated.
     *        基本編輯操作：在 @p pos 刪除 @p delsize 個位元組並插入 @p insdata。
     *        所有編輯都經過這裡：切分／合併各行、重新排版，並更新摺疊。
     * @param deldata [out] the deleted blocks (for undo) 被刪除的區塊（供復原使用）
     * @return the line at @p pos 位於 @p pos 的行
     */
    MadLineIterator DeleteInsertData(wxFileOffset pos,
                                     wxFileOffset delsize, /*OUT*/ xm::BlockVector *deldata,
                                     wxFileOffset inssize, /*IN*/  xm::BlockVector *insdata,
                                     /*OUT*/ int *lineid = nullptr);

    /// Encode chars in the file's encoding into MadMemData. 以檔案的編碼將字元編碼後存入 MadMemData。
    void UCStoBlock(const ucs4_t *ucs, size_t count, MadBlock & block);
    void NewLineToBlock(const wxm::NewLineChar& nl, MadBlock & block)
    {
        UCStoBlock(nl.Value().data(), nl.Value().size(), block);
    }
    void NewLineToBlock(MadBlock & block)
    {
        NewLineToBlock(*m_newline_for_insert, block);
    }

    long MaxLineLength() { return m_MaxLineLength; }
    virtual bool AdjustInsertCount(const ucs4_t *ucs, size_t& count) { return true; }
    /// Insert text at the caret (replacing the selection, overwrite mode, auto-complete pairs).
    /// 在插入點插入文字（會取代選取範圍，並處理覆寫模式與自動補全成對字元）。
    void InsertString(const ucs4_t *ucs, size_t count, bool bColumnEditing, bool moveCaret, bool bSelText);

    wxFileOffset GetRowposXPos(int &xpos, MadLineIterator & lit,
                               int subrowid, wxFileOffset inssize);
    /// Column mode insertion: one line of @p ucs per selected row. 欄模式插入：每個選取列插入 @p ucs 中的一行。
    void InsertColumnString(const ucs4_t *ucs, size_t count, int linecount, bool bColumnEditing, bool bSelText);

    /// Indentation of a line for auto-indent (more after IndentChar, less with UnindentChar).
    /// 自動縮排時一行的縮排（IndentChar 之後增加，UnindentChar 時減少）。
    void GetIndentSpaces(int lineid, MadLineIterator lit, vector <ucs4_t> &spaces, bool autoIndent, bool unindentChar);

    size_t CalcColumns(vector <ucs4_t> &spaces);
    void ConvertColumns(size_t columns, vector <ucs4_t> &spaces);
    void IncreaseIndentSpaces(vector <ucs4_t> &spaces);
    void DecreaseIndentSpaces(vector <ucs4_t> &spaces);

    /// Delete the selected text (or column block). 刪除選取的文字（或欄區塊）。
    MadUndo *DeleteSelection(bool bCorrectCaretPos, vector <int> *rpos, bool bColumnEditing);

    void InsertHexChar(int hc);
    void InsertRawBytes(wxByte *bytes, size_t count, bool overwirte);

    /// Replace several ranges, as one Undo step (Replace All). 取代多個範圍，作為一個復原步驟（全部取代）。
    void OverwriteDataSingle(vector<wxFileOffset> &del_bpos, vector<wxFileOffset> &del_epos,
                             vector<const ucs4_t*> *ins_ucs, vector<wxByte*> *ins_data,
                             vector<wxFileOffset> &ins_len);

    void OverwriteDataMultiple(vector<wxFileOffset> &del_bpos, vector<wxFileOffset> &del_epos,
                               vector<const ucs4_t*> *ins_ucs, vector<wxByte*> *ins_data,
                               vector<wxFileOffset> &ins_len);

    // FindLeft/RightBrace()
    // IN: rowid of begin of lit
    // OUT: rowid of bpi, or -1: not found
    // 尋找配對的左／右括號（考慮語法狀態，略過字串與註解中的括號）
    void FindLeftBrace(/*IN_OUT*/int &rowid, MadLineIterator lit, wxFileOffset linepos, BracePairIndex &bpi);
    void FindRightBrace(/*IN_OUT*/int &rowid, MadLineIterator lit, wxFileOffset linepos, BracePairIndex &bpi);
    void FindBracePairUnderCaretPos();

    void CaretPosUpdate();
    void ForwardNthUChars(MadLineIterator& lit, int32_t n, wxFileOffset lineendpos);
    void DoPrevWord();
    void DoNextWord();

    // update mouse cursor by the mouse position
    /// （中文：依滑鼠位置更新游標形狀：文字區為 I 形，其他地方為箭頭。）
    void UpdateCursor(int mouse_x, int mouse_y);

    virtual int CalcLineNumberAreaWidth(MadLineIterator lit, int lineid, int rowid, int toprow, int rowcount) = 0;
    virtual int GetLineNumberAreaWidth(int number) = 0;

    void InsertColumnText(vector<ucs4_t>& ucs, int lines);
    void InsertRegularText(vector<ucs4_t>& ucs);
    void PasteColumnText();
    void PasteRegularText();
    void PasteRawBytes(bool overwirte);
    void CopyColumnText();
public:
    void CopyRegularText();
    void CopyRawBytes();

protected:
    /// Typed characters. 輸入的字元。
    void OnChar(wxKeyEvent &evt);
    /// Keys with shortcuts (looked up in ms_KeyBindings). 帶有快速鍵的按鍵（在 ms_KeyBindings 中查詢）。
    void OnKeyDown(wxKeyEvent &evt);

    void LogicMouseLeftUp();
    virtual void OnGetFocusByClickAsControl(const wxMouseEvent &evt) {}
    virtual bool NeedNotProcessMouseLeftDown(wxMouseEvent &evt) { return false; }

    void OnMouseLeftDown(wxMouseEvent &evt);
    void OnMouseLeftUp(wxMouseEvent &evt);
    void OnMouseLeftDClick(wxMouseEvent &evt);
    void OnMouseMotion(wxMouseEvent &evt);
    void OnMouseRightUp(wxMouseEvent &evt);
    void OnMouseMiddleUp(wxMouseEvent &evt);

    void OnMouseCaptureLost(wxMouseCaptureLostEvent &evt);

    virtual void OnWXMEditSetFocus() {}
    virtual void OnWXMEditKillFocus();
    void Deselect() { m_Selection = false; }
    void SetRepaintAll(bool val) { m_RepaintAll = val; }

    void OnSetFocus(wxFocusEvent &evt);
    void OnKillFocus(wxFocusEvent &evt);

    void OnSize(wxSizeEvent &evt);
    void OnVScroll(wxScrollEvent &evt);
    void OnHScroll(wxScrollEvent &evt);
    virtual void OnMouseWheel(wxMouseEvent &evt);
    void OnMouseEnterWindow(wxMouseEvent &evt);
    void OnMouseLeaveWindow(wxMouseEvent &evt);

    void OnEraseBackground(wxEraseEvent &evt);
    /// Paint from the bitmaps; only changed rows are redrawn into them. 從點陣圖繪製畫面；只有變動的列才會重畫到點陣圖中。
    void OnPaint(wxPaintEvent &evt);

    virtual void OnPaintInPrinting(wxPaintDC& dc, wxMemoryDC& memdc) = 0;

public:
    void OnSelectionAndStatusChanged()
    {
        DoSelectionChanged();
        DoStatusChanged();
    }

protected:
    /// Hooks for subclasses (status bar, tab title, ...). 供子類別使用的掛鉤（狀態列、分頁標題等）。
    virtual void DoSelectionChanged() {}
    virtual void DoStatusChanged() {}
    virtual void DoToggleWindow() {}
    virtual void DoMouseRightUp() {}

#ifdef __WXMSW__
    WXLRESULT MSWWindowProc(WXUINT message, WXWPARAM wParam, WXLPARAM lParam);
#endif

#if defined(__WXGTK__) && wxMAJOR_VERSION == 2
    void ConnectToFixedKeyPressHandler();
#endif

public:
    MadEdit(wxm::ConfigWriter* cfg_writer, wxWindow* parent, wxWindowID id = wxID_ANY, const wxPoint& pos = wxDefaultPosition,
        const wxSize& size = wxDefaultSize, long style = wxSIMPLE_BORDER|wxWANTS_CHARS);
    virtual ~MadEdit();

    void StopRepaint()
    {
        m_Printing=true;
        m_LastPaintBitmap=-1;
    }

    virtual void ProcessReturnCommand(MadEditCommand command);
    /// Execute an edit command or insert a character (command < 0x110000). 執行編輯命令，或插入字元（command < 0x110000）。
    void ProcessCommand(MadEditCommand command);

protected:
    void BeginSyntaxPrint(bool printSyntax)
    {
        m_Syntax->BeginPrint(printSyntax);
    }
    void EndSyntaxPrint()
    {
        m_Syntax->EndPrint();
    }
    void InitTextFont();
    void InitHexFont();

    void CalcEOLMarkPoints(std::vector<wxPoint>& dest, const std::vector<wxPoint>& src, const wxSize& charsz);
    void CalcSpaceMarkPoints(const wxSize& charsz);
    void CalcEOFMarkPoints(const wxSize& charsz);
    void CalcTabMarkPoints(std::vector<wxPoint>& dest, const wxSize& charsz);

public: // basic functions
    /// Use the syntax with this title; @p manual = chosen by the user. 使用此標題的語法；@p manual 表示由使用者手動選擇。
    void SetSyntax(const wxString &title, bool manual=false);
    MadSyntax* GetSyntax() { return m_Syntax; }
    wxString GetSyntaxTitle() { return m_Syntax->GetTitle(); }
    void ApplySyntaxAttributes(MadSyntax *syn, bool matchTitle);
    void LoadDefaultSyntaxScheme() { MadSyntax::LoadScheme(wxT("Default"), m_Syntax); }

    /// Interpret the bytes in another encoding (no conversion). 以另一種編碼解讀位元組（不轉換內容）。
    void SetEncoding(const std::wstring & encname);
    wxString GetEncodingName() { return m_Encoding->GetName().c_str(); }
    wxString GetEncodingDescription() { return m_Encoding->GetDescription().c_str(); }
    bool IsUnicodeFile() { return m_Encoding->IsUnicodeEncoding(); }

    bool GetRecordCaretMovements() { return m_RecordCaretMovements; }
    void SetRecordCaretMovements(bool value);

    void SetTextFont(const wxString &name, int size, bool forceReset);
    void SetHexFont(const wxString &name, int size, bool forceReset);

    void GetTextFont(wxString &name, int &size)
    {
        name=m_TextFont->GetFaceName();
        size=m_TextFont->GetPointSize();
    }
    void GetHexFont(wxString &name, int &size)
    {
        name=m_HexFont->GetFaceName();
        size=m_HexFont->GetPointSize();
    }

    void SetFont(const wxString &name, int size)
    {
        if(m_EditMode==emHexMode)
        {
            SetHexFont(name, size, false);
        }
        else
        {
            SetTextFont(name, size, false);
        }
    }

    wxFont GetFont()
    {
        if(m_EditMode==emHexMode)
        {
            return *m_HexFont;
        }
        else
        {
            return *m_TextFont;
        }
    }

    void GetFont(wxString &name, int &size)
    {
        if(m_EditMode==emHexMode)
        {
            GetHexFont(name, size);
        }
        else
        {
            GetTextFont(name, size);
        }
    }

    virtual bool SetFont(const wxFont& font) override
    {
        SetFont(font.GetFaceName(), font.GetPointSize());
        return true;
    }

    /// See m_FixedWidthMode. 參見 m_FixedWidthMode。
    void SetFixedWidthMode(bool mode);
    bool GetFixedWidthMode() {return m_FixedWidthMode; }

    void SetLineSpacing(int percent);
    long GetLineSpacing() { return m_LineSpacing; }

    virtual void SetEditMode(MadEditMode mode);
    MadEditMode GetEditMode() {return m_EditMode; }

    void SetTabColumns(long value);
    long GetTabColumns() { return m_TabColumns; }

    void SetIndentColumns(long value)
    {
        if(value>=1 && value<=80)
            m_IndentColumns=value;
    }
    long GetIndentColumns() { return m_IndentColumns; }

    void SetInsertSpacesInsteadOfTab(bool value);
    bool GetInsertSpacesInsteadOfTab() { return m_InsertSpacesInsteadOfTab; }
    void SetWantTab(bool value) { m_WantTab=value; }
    bool GetWantTab() { return m_WantTab; }

    virtual void SetWordWrapMode(MadWordWrapMode mode) = 0;
	virtual MadWordWrapMode GetWordWrapMode() = 0;

    void SetShowEndOfLine(bool value);
    void SetShowTabChar(bool value);
    void SetShowSpaceChar(bool value);
    void SetMarkActiveLine(bool value);

    bool GetShowEndOfLine() { return m_ShowEndOfLine; }
    bool GetShowTabChar() { return m_ShowTabChar; }
    bool GetShowSpaceChar() { return m_ShowSpaceChar; }
    bool GetMarkActiveLine() { return m_MarkActiveLine; }

    void SetShowRightMargin(bool value);
    bool GetShowRightMargin() { return m_ShowRightMargin; }
    void SetRightMarginColumn(long column);
    long GetRightMarginColumn() { return m_RightMarginColumn; }

    void SetMarkBracePair(bool value);
    bool GetMarkBracePair() { return m_MarkBracePair; }

    long GetMaxColumns() { return m_MaxColumns; }
    void SetMaxColumns(long cols);

    bool GetAutoIndent() { return m_AutoIndent; }
    void SetAutoIndent(bool value) { m_AutoIndent=value; }

    void SetAutoCompletePair(bool value) { m_AutoCompletePair=value; }
    bool GetAutoCompletePair() { return m_AutoCompletePair; }

    void SetInsertMode(bool mode);  // true: insert, false: overwrite
    bool IsInsertMode()
    {
        if(m_EditMode==emHexMode)
            return false;
        return m_InsertMode;
    }

    void SetCaretType(MadCaretType type);

    bool GetMouseSelectToCopy() { return m_MouseSelectToCopy; }
    void SetMouseSelectToCopy(bool value) { m_MouseSelectToCopy=value; }
    bool GetMouseSelectToCopyWithCtrlKey() { return m_MouseSelectToCopyWithCtrlKey; }
    void SetMouseSelectToCopyWithCtrlKey(bool value) { m_MouseSelectToCopyWithCtrlKey=value; }

    bool GetMiddleMouseToPaste() { return m_MiddleMouseToPaste; }
    void SetMiddleMouseToPaste(bool value) { m_MiddleMouseToPaste=value; }

    /// Wrap width in pixels for the current wrap mode. 目前換行模式下的換行寬度（像素）。
    int GetMaxWordWrapWidth();
    int GetUCharWidth(ucs4_t uc);
    int GetHexUCharWidth(ucs4_t uc);

    // all are zero-based
    void GetCaretPosition(int &line, int &subrow, wxFileOffset &column);
    wxFileOffset GetCaretPosition() { return m_CaretPos.pos; }

    wxString GetFileName() { return m_Lines->m_Name; }
    wxFileOffset GetFileSize() { return m_Lines->m_Size; }

    bool IsSelected() { return m_Selection; }
    wxFileOffset GetSelectionSize();
    wxFileOffset GetSelectionBeginPos() { return m_Selection ? m_SelectionBegin->pos : -1; }
    wxFileOffset GetSelectionEndPos() { return m_Selection ? m_SelectionEnd->pos : -1; }

    // return -1 for no selection
    void GetSelectionLineId(int &beginline, int &endline);

    int GetLineCount() { return int(m_Lines->m_LineCount); }

    void AppendNewLine(vector<ucs4_t>& newtext, const MadLineIterator& lit, size_t firstrow, size_t lastrow, size_t subrowid);
    /// Convert all newlines to @p nl. 將所有換行字元轉成 @p nl。
    void ConvertNewLine(const wxm::NewLineChar& nl);
    void SetInsertNewLine(const wxm::NewLineChar& nl)
    {
        m_newline_for_insert = &nl;
    }

    const wxm::NewLineChar& GetNewLine()
    {
        return *m_newline;
    }

    const wxm::NewLineChar& GetNewLine4Insert()
    {
        return *m_newline_for_insert;
    }

    bool IsModified() { return m_Modified; }
    time_t GetModificationTime() { return m_ModificationTime; }

    void SetReadOnly(bool value) { m_ReadOnly=value; }
    bool IsReadOnly() { return m_ReadOnly||m_Lines->m_ReadOnly; }
    /// False while a file is shown in hex mode only (not yet formatted as text). 檔案只以十六進位模式顯示（尚未排版為文字）時為 false。
    bool IsTextFile() { return m_Lines->m_MaxLineWidth>=0; }

    virtual bool AdjustStringLength(const wxString& ws, size_t& size) { return true; }
    void GetSelText(wxString &ws);
    void GetText(wxString &ws, bool ignoreBOM = true);
    /// Replace the whole text (one Undo step). 取代全部文字（一個復原步驟）。
    void SetText(const wxString &ws);

    // line: zero based
    // return true for full line, false for partial line
    bool GetLine(wxString &ws, int line, size_t maxlen = 0, bool ignoreBOM = true);
    int GetLineByPos(const wxFileOffset &pos);

    void GetSelHexString(wxString &ws, bool withSpace);

    void GetWordFromCaretPos(wxString &ws)
    { SelectWordFromCaretPos(&ws); }

    void Delete() { ProcessCommand(ecDelete); }
    void CutLine() { ProcessCommand(ecCutLine); }
    void DeleteLine() { ProcessCommand(ecDeleteLine); }
    void InsertTabChar() { ProcessCommand(ecInsertTabChar); }
    void InsertDateTime() { ProcessCommand(ecInsertDateTime); }

    void SelectAll();
    void CutToClipboard();
    void CopyToClipboard();
    /// Paste text, a column block, or raw bytes in hex mode. 貼上文字、欄區塊，或在十六進位模式中貼上原始位元組。
    void PasteFromClipboard(bool overwirte);
    /// Is there something to paste? (On GTK: just "not read-only", see v2.0.1.) 是否有可貼上的內容？（GTK 上只檢查「非唯讀」，參見 v2.0.1。）
    bool CanPaste();

    bool CanUndo()
    {
        return m_UndoBuffer->CanUndo(!m_RecordCaretMovements);
    }
    bool CanRedo()
    {
        return m_UndoBuffer->CanRedo(!m_RecordCaretMovements);
    }
    void Undo();
    void Redo();

    void GoToLine(int line);
    /// Move the caret and optionally select [selbeg, selend]. 移動插入點，並可選取 [selbeg, selend]。
    void SetCaretPosition(wxFileOffset pos, wxFileOffset selbeg=-1, wxFileOffset selend=-1);
    size_t GetCaretCount() const { return m_ExtraCarets.size() + 1; }
    void ClearExtraCarets();

    bool HasBracePair() { return m_Syntax->m_LeftBrace.size()!=0; }
    void GoToLeftBrace() { ProcessCommand(ecLeftBrace); }
    void GoToRightBrace() { ProcessCommand(ecRightBrace); }

    virtual wxm::WXMSearcher* Searcher(bool inhex, bool use_regex) = 0;

    /// Open a file (see MadLines::LoadFromFile()). 開啟檔案（參見 MadLines::LoadFromFile()）。
    bool LoadFromFile(const wxString& filename, const std::wstring& encoding=wxEmptyString, bool hexmode=false);
    bool SaveToFile(const wxString& filename);

    struct WXMLocations
    {
        wxFileOffset pos;
        int toprow;
        LineNumberList bmklinenums;
    };

    // save & restore caret position and bookmarks in Reload(), ConvertEncoding()
    WXMLocations SaveLocations();
    void RestoreLocations(const WXMLocations& loc);

    /**
     * @brief Save to the file name; ask for a name if there is none (or @p saveas).
     *        儲存到原本的檔名；沒有檔名（或 @p saveas）時詢問使用者。
     * @param ask ask "Save changes?" first 先詢問「是否儲存變更？」
     * @return wxID_YES (saved), wxID_NO (not saved) or wxID_CANCEL
     *         wxID_YES（已儲存）、wxID_NO（未儲存）或 wxID_CANCEL
     */
    int Save(bool ask, const wxString &title, bool saveas);

public: // advanced functions
    /// Convert the text to another encoding (and optionally between Chinese variants).
    /// 將文字轉換為另一種編碼（並可同時進行中文繁簡轉換）。
    void ConvertEncoding(const std::wstring & newenc, MadConvertEncodingFlag flag);
    void ConvertChinese(MadConvertEncodingFlag flag);

    bool HasBOM()
    {
        return m_Lines->m_LineList.begin()->m_RowIndices[0].m_Start != 0;
    }
    /// Add or remove the BOM (Unicode encodings). 加入或移除 BOM（Unicode 編碼）。
    void ToggleBOM();

    bool EditingInHexAera()
    {
        return m_EditMode == emHexMode && m_CaretAtHexArea;
    }

    void IncreaseDecreaseIndent(bool incIndent);
    bool HasLineComment() { return !m_Syntax->m_LineComment.empty(); }
    /// Add / remove the first LineComment of the syntax at the selected lines. 在選取的行加上／移除語法的第一個行註解字串。
    void CommentUncomment(bool comment);

    void ToUpperCase();
    void ToLowerCase();
    void InvertCase();
    void ToHalfWidth(bool ascii=true, bool japanese=true, bool korean=true, bool other=true);
    void ToFullWidth(bool ascii=true, bool japanese=true, bool korean=true, bool other=true);

    // startline<0 : sort all lines; otherwise sort [beginline, endline]
    // beginline < 0：排序所有行；否則排序 [beginline, endline]
    void SortLines(MadSortFlags flags, int beginline, int endline);

    // convert WordWraps to NewLine-chars in the SelText or whole file
    // 將選取文字（或整個檔案）中的自動換行轉成換行字元
    void ConvertWordWrapToNewLine();
    // convert NewLine-chars to WordWraps in the SelText
    // 將選取文字中的換行字元轉成自動換行（合併成一行）
    void ConvertNewLineToWordWrap();

    /// Spaces <-> tabs at the tab stops in the selection; ConvertIndentSpacesToTabs() converts
    /// only the indentation, @p spaces per tab (whole document if nothing is selected).
    /// 依定位點在選取範圍中轉換空白與 Tab；ConvertIndentSpacesToTabs() 只轉換縮排，
    /// 每 @p spaces 個空白轉成一個 Tab（未選取時處理整份文件）。
    void ConvertSpaceToTab();
    int ConvertIndentSpacesToTabs(int spaces);
    void ConvertTabToSpace();

    void CopyAsHexString(bool withSpace);


    /// Count bytes, words, chars, spaces, ... of the selection or the document. 統計選取範圍或整份文件的位元組、單字、字元、空白等數量。
    void WordCount(bool selection, wxm::WordCountData& data);

    virtual LineNumberList SaveBookmarkLineNumberList() = 0;
    virtual void RestoreBookmarkByLineNumberList(const LineNumberList& linenums) = 0;

public:
    /// Find in Files: skip syntax detection and similar work for speed. 在檔案中尋找：略過語法偵測等工作以提高速度。
    void SetSearchOptions(bool bUseDefaultSyntax, bool bSearchWholeWord)
    {
        m_UseDefaultSyntax = bUseDefaultSyntax;
        m_SearchWholeWord = bSearchWholeWord;
    }

protected:
    void SetClientAreaSize(int w, int h) { m_ClientWidth = w; m_ClientHeight = h; }
    void HideScrollBars();

protected: // Printing functions
    void SetHexPrinting() { m_Printing = 1; }
    void SetTextPrinting() { m_Printing = -1; }
    void SetNoPrinting() { m_Printing = 0; }
    // m_Printing：0 = 未列印，< 0 = 列印文字，> 0 = 列印十六進位
    int m_Printing;     // 0: no, <0: Text, >0: Hex
    bool TextPrinting() { return m_Printing<0; }
    bool HexPrinting()  { return m_Printing>0; }
    bool InPrinting()   { return m_Printing!=0; }

private:

    virtual void SetClientSizeData(int w, int h);
    void UpdateClientBitmap();

    static wxMilliClock_t GetTripleClickInterval();

// 修正某些舊版 VMware 上 wxDC.Blit(wxINVERT) 無效的問題：改用 InvertRect 指向的函式
public: // fix wxDC.Blit(wxINVERT) not work on some old versions of VMWare
    typedef void (MadEdit::*InvertRectPtr)(wxDC *dc, int x, int y, int w, int h);
    InvertRectPtr InvertRect;
    void InvertRectNormal(wxDC *dc, int x, int y, int w, int h);
    void InvertRectManual(wxDC *dc, int x, int y, int w, int h);
};

/// If all chars are < 0x100, read them as UTF-8 bytes (fix of mis-decoded strings).
/// 若所有字元都 < 0x100，就把它們當成 UTF-8 位元組重新解碼（修正被錯誤解碼的字串）。
wxString FixUTF8ToWCS(const wxString &str);
/// Parse a decimal or 0x hex 64-bit integer. 解析十進位或 0x 開頭十六進位的 64 位元整數。
bool StrToInt64(wxString str, wxInt64 &i64);

#endif
