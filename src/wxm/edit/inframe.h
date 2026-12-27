///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        wxm/edit/inframe.h
// Description: Embedded wxMEdit in Main Frame
// Copyright:   2014-2023  JiaYanwei   <wxmedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file inframe.h
 * @brief The editor as used in a tab of the main window.
 *        主視窗分頁中所使用的編輯器。
 *
 * InFrameWXMEdit adds to MadEdit what only makes sense inside the main
 * window: the status bar fields, the tab title, line numbers with the
 * bookmark and fold margin, printing, bookmarks, reloading, and some Tools
 * menu functions.
 * InFrameWXMEdit 在 MadEdit 之上加入只在主視窗中才有意義的功能：狀態列欄位、
 * 分頁標題、含書籤與摺疊邊欄的行號區、列印、書籤、重新載入，以及部分
 * 「工具」選單的功能。
 */
#ifndef _WXMEDIT_INFRAME_H_
#define _WXMEDIT_INFRAME_H_

#include "simple.h"

#include <unicode/numfmt.h>
#include <boost/scoped_ptr.hpp>

namespace wxm
{

/// Editor in a main window tab. 位於主視窗分頁中的編輯器。
struct InFrameWXMEdit : public MadEdit
{
	virtual void SetWordWrapMode(MadWordWrapMode mode) override;
	virtual MadWordWrapMode GetWordWrapMode() override { return m_WordWrapMode; }

	/// Tools: remove spaces at line ends. 工具：移除行尾空白。
	void TrimTrailingSpaces();
	/// Tools: insert numbers on several lines (column mode). 工具：在多行插入流水號（欄模式）。
	void InsertEnumeration();
	/// Tools: align the text right of the caret column on all selected lines. 工具：將所有選取行中插入點欄位右側的文字對齊。
	void ColumnAlign();
	/// Paste the clipboard as a column block. 以欄區塊方式貼上剪貼簿內容。
	void ColumnPaste();

	virtual bool CanShowSearchHighlight() override { return !InPrinting(); }
	/// Width of the fold marker margin (0 if the syntax has no folding). 摺疊標記邊欄的寬度（語法沒有摺疊時為 0）。
	virtual int FoldMarginWidth() override;

	virtual bool BookmarkVisible() { return m_bookmark_visible; }
	virtual void SetBookmarkVisible(bool visible);

	virtual LineNumberList SaveBookmarkLineNumberList() override;
	virtual void RestoreBookmarkByLineNumberList(const LineNumberList& linenums) override;

	/// Printing: BeginPrint() saves the display settings and paginates,
	/// PrintPage() draws one page, EndPrint() restores the settings.
	/// 列印：BeginPrint() 保存顯示設定並分頁，PrintPage() 繪製一頁，EndPrint() 還原設定。
	void BeginPrint(const wxRect &printRect);
	bool PrintPage(wxDC *dc, int pageNum);
	void EndPrint();
	int  GetPrintPageCount() { return m_PrintPageCount; }

	bool LineNumberVisible() { return m_linenum_visible; }
	void SetLineNumberVisible(bool value);

	void ToggleBookmark();
	void GotoNextBookmark();
	void GotoPreviousBookmark();
	void ClearAllBookmarks();
	bool BookmarkExist() { return m_Lines->m_LineList.BookmarkExist(); }

	virtual WXMSearcher* Searcher(bool inhex, bool use_regex) override
	{
		return m_auto_searcher.Searcher(inhex, use_regex);
	}


	/// Reload the file from disk (asks first if modified); keeps the encoding, mode, caret and bookmarks.
	/// 從磁碟重新載入檔案（若已修改會先詢問）；保留編碼、模式、插入點與書籤。
	bool Reload();
	// if the file is modified by another app, reload it.
	/// 若檔案被其他程式修改，就重新載入（必要時先詢問）。
	bool ReloadByModificationTime();

	InFrameWXMEdit(wxWindow* parent, wxWindowID id, const wxPoint& pos, const wxSize& size, long style);
	virtual ~InFrameWXMEdit();
private:
	/// Update the status bar: line/column, char position, selection size or caret count.
	/// 更新狀態列：行／欄、字元位置、選取大小或插入點數量。
	virtual void DoSelectionChanged() override;
	/// Update the tab title (modified mark) and the encoding / mode fields. 更新分頁標題（已修改標記）與編碼／模式欄位。
	virtual void DoStatusChanged() override;
	virtual void DoToggleWindow() override;
	/// Show the context menu (the Edit menu). 顯示右鍵選單（即「編輯」選單）。
	virtual void DoMouseRightUp() override;

	virtual int CalcLineNumberAreaWidth(MadLineIterator lit, int lineid, int rowid, int toprow, int rowcount) override;
	virtual int GetLineNumberAreaWidth(int number) override;
	virtual int CachedLineNumberAreaWidth() override { return m_LineNumberAreaWidth; }
	virtual void CacheLineNumberAreaWidth(int width) override { m_LineNumberAreaWidth = width; }

	/// Draw the left margin: background, fold marker, bookmark, line number.
	/// 繪製左側邊欄：背景、摺疊標記、書籤、行號。
	virtual void PaintLineNumberArea(const wxColor & bgcolor, wxDC * dc, const wxRect& rect, bool is_trailing_subrow, MadLineIterator lineiter, int lineid, int text_top) override;

	virtual void OnPaintInPrinting(wxPaintDC& dc, wxMemoryDC& memdc) override;
	virtual bool ManuallyCancelHexToText() override;

	void BeginTextPrinting();
	void BeginHexPrinting();
	void PrintTextPage(wxDC *dc, int pageNum);
	void PrintHexPage(wxDC *dc, int pageNum);
	void EndTextPrinting();
	void EndHexPrinting();

	bool LineNumberAreaVisible() { return m_linenum_visible || m_bookmark_visible; }

	wxString FormattedNumber(int64_t num);

	int             m_LineNumberAreaWidth;
	bool            m_linenum_visible;
	bool            m_bookmark_visible;
	MadWordWrapMode m_WordWrapMode;

	int             m_old_ClientWidth;
	int             m_old_ClientHeight;
	MadWordWrapMode m_old_WordWrapMode;
	bool            m_old_Selection;
	bool            m_old_linenum_visible;
	bool            m_old_ShowEndOfLine, m_old_ShowSpaceChar, m_old_ShowTabChar;
	int             m_old_LeftMarginWidth;
	int             m_old_DrawingXPos;
	bool            m_old_CaretAtHexArea;

	// temporary wxMEdit to print Hex-Data
	/// (a temporary editor that formats the hex dump while printing) （列印時用來排版十六進位內容的暫時編輯器）
	HexPrintingWXMEdit* m_HexPrintWXMEdit;

	int m_PrintPageCount;
	wxRect m_PrintRect;
	bool m_PrintSyntax;
	int m_RowCountPerPage;
	int m_RowCountPerHexLine;
	int m_HexLineCountPerPage;
	int m_PrintOffsetHeader;
	int m_PrintTotalHexLineCount;

	AutoSearcher m_auto_searcher;
	/// Locale number format for the status bar (thousands separators). 狀態列使用的本地數字格式（千分位）。
	boost::scoped_ptr <icu::NumberFormat> m_numfmt;
};

} //namespace wxm

#endif //_WXMEDIT_INFRAME_H_
