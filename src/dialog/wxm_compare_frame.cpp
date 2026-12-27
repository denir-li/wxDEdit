///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        dialog/wxm_compare_frame.cpp
// Description: side-by-side comparison of two documents (like Meld),
//              merging of blocks, patch export / apply / view
// Copyright:   2026  Denir Li  <denir-li@users.noreply.github.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxm_compare_frame.cpp
 * @brief The compare window: DiffView draws the two texts, the gutter with
 *        merge buttons and the overview; CompareFrame holds the documents,
 *        computes the differences and handles merging, saving and patches.
 *        比較視窗：DiffView 負責繪製兩側文字、含合併按鈕的中間欄與總覽列；
 *        CompareFrame 保存兩份文件、計算差異，並處理合併、存檔與 patch。
 *
 * The texts are copied from the editors when the window opens (or on
 * Refresh); merges change only these copies until a side is saved.
 * 開啟視窗（或按重新整理）時，會從編輯器複製文字；在存檔之前，合併只會
 * 修改這些複本。
 */
#include "wxm_compare_frame.h"
#include "../wxm/diff_engine.h"
#include "../wxmedit_frame.h"
#include "../wxmedit/wxmedit.h"
#include "../wxm/edit/inframe.h"

#include <wx/dcbuffer.h>
#include <wx/filename.h>
#include <wx/ffile.h>
#include <wx/convauto.h>
#include <wx/filedlg.h>
#include <wx/combobox.h>
#include <wx/choice.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/statline.h>
#include <map>
#include <algorithm>

#ifdef _DEBUG
#include <crtdbg.h>
#define new new(_NORMAL_BLOCK ,__FILE__, __LINE__)
#endif

extern wxm::InFrameWXMEdit* g_active_wxmedit;

namespace wxm
{

using namespace wxm::diff;

bool IsEditorOpen(MadEdit* edit)
{
	if (edit == nullptr || g_MainFrame == nullptr || g_MainFrame->m_Notebook == nullptr)
		return false;
	int count = int(g_MainFrame->m_Notebook->GetPageCount());
	for (int id = 0; id < count; ++id)
		if ((MadEdit*)(InFrameWXMEdit*)g_MainFrame->m_Notebook->GetPage(id) == edit)
			return true;
	return false;
}

namespace
{

/// File name of a document, or its tab title if it was never saved. 文件的檔名；若從未存檔則使用分頁標題。
wxString EditorTitle(MadEdit* edit)
{
	wxString fn = edit->GetFileName();
	if (!fn.IsEmpty())
		return fn;
	int id = g_MainFrame->m_Notebook->GetPageIndex((InFrameWXMEdit*)edit);
	return (id >= 0)? g_MainFrame->m_Notebook->GetPageText(id): wxString(wxT("?"));
}

/// A BOM is kept aside, so it is never shown as a difference. BOM 另外保存，因此不會被顯示為差異。
const wxUniChar BOM(0xFEFF);

/**
 * @brief One side of the comparison: its lines, newline, final newline and BOM.
 *        比較的其中一側：各行內容、換行字元、結尾是否有換行字元，以及 BOM。
 */
struct DiffSide
{
	MadEdit* edit;            // the document, or nullptr (patch result, fragments)
	wxString title;
	std::vector<wxString> lines;
	wxString newline;
	bool eol;
	bool bom;
	bool dirty;
	bool editable;            // merges may change it (and it can be saved)

	DiffSide(): edit(nullptr), eol(true), bom(false), dirty(false), editable(false) {}

	void LoadFromEditor(MadEdit* e)
	{
		edit = e;
		title = EditorTitle(e);
		wxString text;
		e->GetText(text, false);
		SetText(text);
		dirty = false;
		editable = !e->IsReadOnly();
	}

	void SetText(const wxString& text)
	{
		bom = (!text.IsEmpty() && text[0] == BOM);
		SplitLines(bom? text.Mid(1): text, lines, newline, eol);
	}

	wxString GetText() const
	{
		wxString t = JoinLines(lines, newline, eol);
		return bom? wxString(BOM) + t: t;
	}
};

/// Row::hunk value of rows outside the differences. 差異範圍以外的列，其 Row::hunk 值。
enum { ROW_EQUAL = -1 };

/// A display row: the line shown on each side (-1 = an empty filler row).
/// 一個顯示列：兩側各自顯示的行（-1 表示空白的填補列）。
struct Row
{
	int l, r;   // line indexes, -1 = filler
	int hunk;   // ROW_EQUAL or the hunk index
	Row(int a, int b, int h): l(a), r(b), hunk(h) {}
};

class CompareFrame;

/**
 * @brief The drawing area: left text | gutter | right text | overview.
 *        繪製區域：左側文字 | 中間欄 | 右側文字 | 總覽列。
 *
 * It scrolls by rows vertically and by characters horizontally; both text
 * panes scroll together.
 * 垂直方向以列為單位捲動，水平方向以字元為單位捲動；兩側文字窗格同步捲動。
 */
class DiffView : public wxScrolledCanvas
{
public:
	DiffView(CompareFrame* frame, wxWindow* parent);
	void UpdateLayout();
	void ScrollToRow(int row);
	int TopRow() const { int x, y; GetViewStart(&x, &y); return y; }
	int VisibleRows() const { return std::max(1, GetClientSize().GetHeight() / m_RowH); }

private:
	void OnPaint(wxPaintEvent& evt);
	void OnSize(wxSizeEvent& evt);
	void OnLeftDown(wxMouseEvent& evt);
	void OnMotion(wxMouseEvent& evt);
	void OnKeyDown(wxKeyEvent& evt);

	/// Compute the x positions of the parts (line number width, pane width, ...).
	/// 計算各部分的 x 位置（行號寬度、窗格寬度等）。
	void Layout(int& lnw, int& panew, int& gutterx, int& rightx, int& mapx) const;
public:
	/// Width of a text in character cells (tabs expanded, wide chars count 2).
	/// 文字以字元格計算的寬度（展開 Tab，全形字元算 2 格）。
	int TextWidthChars(const wxString& s) const;
private:
	/// Draw one line; characters marked in @p changed get the inline background.
	/// 繪製一行；@p changed 中標記的字元使用行內差異背景色。
	void DrawLine(wxDC& dc, int x, int y, const wxRect& clip, const wxString& s,
	              const std::vector<bool>* changed, const wxColour& fg, const wxColour& inlineBg);
	/// Is (mx, my) on a merge button? Gives the hunk and the direction. (mx, my) 是否在合併按鈕上？並傳回區段與方向。
	bool HitButton(int mx, int my, int& hunk, bool& toRight) const;

	CompareFrame* m_Frame;
	wxFont m_Font;
	int m_CharW, m_RowH;
	int m_TabCols;
	DECLARE_EVENT_TABLE()
};

// --- the window ------------------------------------------------------------
enum
{
	ID_PREV = wxID_HIGHEST + 3100, ID_NEXT, ID_IGNORE_WS, ID_IGNORE_CASE, ID_REFRESH,
	ID_UNDO_MERGE, ID_SAVE_LEFT, ID_SAVE_RIGHT, ID_EXPORT, ID_FILECHOICE
};

/**
 * @brief The compare window. In patch mode the left side is the original
 *        file and the right side the patched text (not editable).
 *        比較視窗。在 patch 模式下，左側為原始檔案，右側為套用 patch 後的文字（不可編輯）。
 */
class CompareFrame : public wxFrame
{
	friend class DiffView;
public:
	// compare two documents
	CompareFrame(wxWindow* parent, MadEdit* left, MadEdit* right);
	// view a patch
	CompareFrame(wxWindow* parent, const std::vector<PatchFile>& files, const wxString& patchPath);

	/// Compute the differences again and rebuild the display rows. 重新計算差異並重建顯示列。
	void Recompare();
	/// Copy difference @p hunk to the other side (an undo state is saved first).
	/// 將差異 @p hunk 複製到另一側（會先保存一個復原狀態）。
	void Merge(int hunk, bool toRight);
	/// Go to the next (+1) or previous (-1) difference. 移到下一個（+1）或上一個（-1）差異。
	void GoHunk(int dir);

private:
	void Create(wxWindow* parent, const wxString& title, bool patchMode);
	/// Patch mode: show file @p idx of the patch. patch 模式：顯示 patch 中的第 @p idx 個檔案。
	void LoadPatchFile(int idx);
	void UpdateTitles();
	void UpdateStatus();
	void UpdateColors();
	/// Put the merged text into the document (one Undo step) and save it. 將合併後的文字放回文件（一個復原步驟）並存檔。
	bool SaveSide(int s);
	/// Ask whether to save merged sides; false if the user cancels. 詢問是否儲存已合併的一側；使用者取消時傳回 false。
	bool AskSaveChanges();
	/// Changed characters of a row of a hunk (cached in m_Inline). 某區段中一列的差異字元（快取於 m_Inline）。
	const std::vector<bool>* InlineChanges(int row, bool right);

	void OnPrev(wxCommandEvent&) { GoHunk(-1); }
	void OnNext(wxCommandEvent&) { GoHunk(+1); }
	void OnOption(wxCommandEvent&);
	void OnRefresh(wxCommandEvent&);
	void OnUndoMerge(wxCommandEvent&);
	void OnSaveLeft(wxCommandEvent&) { SaveSide(0); }
	void OnSaveRight(wxCommandEvent&) { SaveSide(1); }
	void OnExport(wxCommandEvent&);
	void OnFileChoice(wxCommandEvent&);
	void OnClose(wxCloseEvent&);
	void OnUpdateUI(wxUpdateUIEvent&);

	DiffSide m_Side[2];
	Options m_Opt;
	std::vector<Hunk> m_Hunks;
	/// First display row of every hunk. 每個區段的第一個顯示列。
	std::vector<int> m_HunkRow;
	std::vector<Row> m_Rows;
	/// False if the diff was cut short (very large files). 差異比對被提前中止時為 false（檔案非常大時）。
	bool m_Complete;
	int m_Current;          // current hunk (navigation), -1 = none
	int m_MaxChars;         // longest line in chars (tabs expanded)

	/// Cache of inline (character) differences by row. 依列快取的行內（字元）差異。
	std::map<int, std::pair<std::vector<bool>, std::vector<bool> > > m_Inline;

	/// Merge undo: the lines of both sides before a merge. 合併的復原：合併前兩側的各行內容。
	struct UndoState { std::vector<wxString> l, r; bool dl, dr; };
	std::vector<UndoState> m_Undo;

	// patch view
	bool m_PatchMode;
	std::vector<PatchFile> m_PatchFiles;
	wxString m_PatchPath;
	int m_PatchIndex;
	wxString m_PatchWarning; // hunks that cannot be applied

	wxColour m_Bg, m_Fg, m_NumFg, m_Filler, m_Ins, m_Del, m_Chg, m_InlineChg, m_Sep, m_Accent;

	DiffView* m_View;
	wxStaticText* m_TitleL;
	wxStaticText* m_TitleR;
	wxStaticText* m_Status;
	wxCheckBox* m_IgnoreWS;
	wxCheckBox* m_IgnoreCase;
	wxChoice* m_FileChoice;

	DECLARE_EVENT_TABLE()
};

BEGIN_EVENT_TABLE(DiffView, wxScrolledCanvas)
	EVT_PAINT(DiffView::OnPaint)
	EVT_SIZE(DiffView::OnSize)
	EVT_LEFT_DOWN(DiffView::OnLeftDown)
	EVT_MOTION(DiffView::OnMotion)
	EVT_KEY_DOWN(DiffView::OnKeyDown)
END_EVENT_TABLE()

BEGIN_EVENT_TABLE(CompareFrame, wxFrame)
	EVT_BUTTON(ID_PREV, CompareFrame::OnPrev)
	EVT_BUTTON(ID_NEXT, CompareFrame::OnNext)
	EVT_CHECKBOX(ID_IGNORE_WS, CompareFrame::OnOption)
	EVT_CHECKBOX(ID_IGNORE_CASE, CompareFrame::OnOption)
	EVT_BUTTON(ID_REFRESH, CompareFrame::OnRefresh)
	EVT_BUTTON(ID_UNDO_MERGE, CompareFrame::OnUndoMerge)
	EVT_BUTTON(ID_SAVE_LEFT, CompareFrame::OnSaveLeft)
	EVT_BUTTON(ID_SAVE_RIGHT, CompareFrame::OnSaveRight)
	EVT_BUTTON(ID_EXPORT, CompareFrame::OnExport)
	EVT_CHOICE(ID_FILECHOICE, CompareFrame::OnFileChoice)
	EVT_MENU(ID_PREV, CompareFrame::OnPrev)
	EVT_MENU(ID_NEXT, CompareFrame::OnNext)
	EVT_MENU(ID_UNDO_MERGE, CompareFrame::OnUndoMerge)
	EVT_UPDATE_UI(ID_UNDO_MERGE, CompareFrame::OnUpdateUI)
	EVT_UPDATE_UI(ID_SAVE_LEFT, CompareFrame::OnUpdateUI)
	EVT_UPDATE_UI(ID_SAVE_RIGHT, CompareFrame::OnUpdateUI)
	EVT_UPDATE_UI(ID_PREV, CompareFrame::OnUpdateUI)
	EVT_UPDATE_UI(ID_NEXT, CompareFrame::OnUpdateUI)
	EVT_UPDATE_UI(ID_EXPORT, CompareFrame::OnUpdateUI)
	EVT_CLOSE(CompareFrame::OnClose)
END_EVENT_TABLE()

/// Blend two colors. 混合兩種顏色。
wxColour Mix(const wxColour& a, const wxColour& b, double t) // t = weight of b
{
	return wxColour((unsigned char)(a.Red() * (1 - t) + b.Red() * t),
	                (unsigned char)(a.Green() * (1 - t) + b.Green() * t),
	                (unsigned char)(a.Blue() * (1 - t) + b.Blue() * t));
}

/// East Asian wide characters take two cells. 東亞全形字元佔兩格。
bool IsWide(wxUniChar c)
{
	unsigned int u = c.GetValue();
	return (u >= 0x1100 && u <= 0x115F) || (u >= 0x2E80 && u <= 0xA4CF) || (u >= 0xAC00 && u <= 0xD7A3) ||
	       (u >= 0xF900 && u <= 0xFAFF) || (u >= 0xFE30 && u <= 0xFE4F) || (u >= 0xFF00 && u <= 0xFF60) ||
	       (u >= 0xFFE0 && u <= 0xFFE6) || (u >= 0x20000 && u <= 0x3FFFD);
}

// ===========================================================================
// DiffView

DiffView::DiffView(CompareFrame* frame, wxWindow* parent)
	: wxScrolledCanvas(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxHSCROLL | wxWANTS_CHARS | wxFULL_REPAINT_ON_RESIZE),
	  m_Frame(frame), m_CharW(8), m_RowH(16), m_TabCols(4)
{
	SetBackgroundStyle(wxBG_STYLE_PAINT);

	// the font of the editor
	// 使用編輯器的字型
	wxString name;
	int size = 10;
	MadEdit* e = g_active_wxmedit;
	if (frame->m_Side[0].edit != nullptr && IsEditorOpen(frame->m_Side[0].edit))
		e = frame->m_Side[0].edit;
	if (e != nullptr)
	{
		e->GetTextFont(name, size);
		m_TabCols = (int)e->GetTabColumns();
	}
	m_Font = wxFont(size, wxFONTFAMILY_MODERN, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL, false, name);
	if (!m_Font.IsOk())
		m_Font = wxFont(size, wxFONTFAMILY_MODERN, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
	SetFont(m_Font);

	wxClientDC dc(this);
	dc.SetFont(m_Font);
	m_CharW = std::max(1, dc.GetTextExtent(wxT("MMMMMMMMMM")).GetWidth() / 10);
	m_RowH = dc.GetCharHeight() + 2;
	SetScrollRate(m_CharW, m_RowH);
}

int DiffView::TextWidthChars(const wxString& s) const
{
	int col = 0;
	for (wxString::const_iterator it = s.begin(); it != s.end(); ++it)
	{
		if (*it == wxT('\t'))
			col = (col / m_TabCols + 1) * m_TabCols;
		else
			col += IsWide(*it)? 2: 1;
	}
	return col;
}

void DiffView::Layout(int& lnw, int& panew, int& gutterx, int& rightx, int& mapx) const
{
	const int w = GetClientSize().GetWidth();
	size_t maxl = std::max(m_Frame->m_Side[0].lines.size(), m_Frame->m_Side[1].lines.size());
	int digits = 3;
	while (maxl >= 1000) { maxl /= 10; ++digits; }
	lnw = m_CharW * digits + 10;
	const int gutterw = 56, mapw = 14;
	panew = std::max(40, (w - mapw - gutterw - 2 * lnw) / 2);
	gutterx = lnw + panew;
	rightx = gutterx + gutterw;
	mapx = w - mapw;
}

void DiffView::UpdateLayout()
{
	int lnw, panew, gx, rx, mx;
	Layout(lnw, panew, gx, rx, mx);
	// horizontal scrolling: only the overflow of the text panes
	// 水平捲動範圍：只有超出文字窗格的部分
	int textw = (m_Frame->m_MaxChars + 2) * m_CharW;
	int virtw = GetClientSize().GetWidth() + std::max(0, textw - panew);
	SetVirtualSize(virtw, (int)m_Frame->m_Rows.size() * m_RowH + m_RowH);
	Refresh();
}

void DiffView::ScrollToRow(int row)
{
	int x, y;
	GetViewStart(&x, &y);
	Scroll(x, std::max(0, row));
	Refresh();
}

void DiffView::OnSize(wxSizeEvent& evt)
{
	UpdateLayout();
	evt.Skip();
}

/// See the declaration. 說明見宣告處。
void DiffView::DrawLine(wxDC& dc, int x, int y, const wxRect& clip, const wxString& s,
                        const std::vector<bool>* changed, const wxColour& fg, const wxColour& inlineBg)
{
	// segments of equal "changed" state, tabs expanded
	// 依「是否不同」切成數段繪製，並展開 Tab
	wxString seg;
	bool segChanged = false;
	int col = 0;
	const int textY = y + 1;
	dc.SetTextForeground(fg);

	auto flush = [&]()
	{
		if (seg.IsEmpty())
			return;
		int w = dc.GetTextExtent(seg).GetWidth();
		if (x + w >= clip.GetLeft() && x <= clip.GetRight())
		{
			if (segChanged)
			{
				dc.SetBrush(wxBrush(inlineBg));
				dc.SetPen(*wxTRANSPARENT_PEN);
				dc.DrawRectangle(x, y, w, m_RowH);
			}
			dc.DrawText(seg, x, textY);
		}
		x += w;
		seg.clear();
	};

	size_t i = 0;
	for (wxString::const_iterator it = s.begin(); it != s.end(); ++it, ++i)
	{
		bool ch = (changed != nullptr && i < changed->size() && (*changed)[i]);
		if (ch != segChanged)
		{
			flush();
			segChanged = ch;
		}
		if (*it == wxT('\t'))
		{
			int next = (col / m_TabCols + 1) * m_TabCols;
			seg.Append(wxT(' '), next - col);
			col = next;
		}
		else
		{
			seg += *it;
			col += IsWide(*it)? 2: 1;
		}
		if (x > clip.GetRight() + 2000) // far right: stop measuring
			break;
	}
	flush();
}

/// Paint the visible rows of both sides, the gutter bands and buttons, and the overview.
/// 繪製兩側可見的各列、中間欄的連接帶與按鈕，以及總覽列。
void DiffView::OnPaint(wxPaintEvent&)
{
	wxAutoBufferedPaintDC dc(this);
	CompareFrame* f = m_Frame;
	const wxSize cs = GetClientSize();

	dc.SetBackground(wxBrush(f->m_Bg));
	dc.Clear();
	dc.SetFont(m_Font);

	int lnw, panew, gx, rx, mx;
	Layout(lnw, panew, gx, rx, mx);
	int vx, vy;
	GetViewStart(&vx, &vy);
	const int hoff = vx * m_CharW;
	const int top = vy;
	const int nrows = (int)f->m_Rows.size();
	const int vis = cs.GetHeight() / m_RowH + 2;
	const int lx = 0;

	const wxRect leftText(lx + lnw, 0, panew, cs.GetHeight());
	const wxRect rightText(rx + lnw, 0, panew - (rx + lnw + panew > mx? rx + lnw + panew - mx: 0), cs.GetHeight());

	for (int k = 0; k < vis && top + k < nrows; ++k)
	{
		const int ri = top + k;
		const Row& row = f->m_Rows[ri];
		const int y = k * m_RowH;

		for (int side = 0; side < 2; ++side)
		{
			const int line = side? row.r: row.l;
			const int other = side? row.l: row.r;
			const wxRect& tr = side? rightText: leftText;
			const int numx = side? rx: lx;

			wxColour bg = f->m_Bg;
			if (row.hunk != ROW_EQUAL)
			{
				if (line < 0) bg = f->m_Filler;
				else if (other < 0) bg = side? f->m_Ins: f->m_Del;
				else bg = f->m_Chg;
			}
			if (bg != f->m_Bg)
			{
				dc.SetBrush(wxBrush(bg));
				dc.SetPen(*wxTRANSPARENT_PEN);
				dc.DrawRectangle(numx, y, lnw + tr.GetWidth(), m_RowH);
			}
			if (line < 0)
				continue;

			// line number
			dc.SetTextForeground(f->m_NumFg);
			wxString num = wxString::Format(wxT("%d"), line + 1);
			int nw = dc.GetTextExtent(num).GetWidth();
			dc.DrawText(num, numx + lnw - nw - 6, y + 1);

			// text
			const std::vector<bool>* inl = nullptr;
			if (row.hunk != ROW_EQUAL && other >= 0)
				inl = f->InlineChanges(ri, side == 1);
			dc.SetClippingRegion(tr);
			DrawLine(dc, tr.GetLeft() + 3 - hoff, y, tr, f->m_Side[side].lines[line], inl, f->m_Fg, f->m_InlineChg);
			dc.DestroyClippingRegion();
		}
	}

	// separators between the line numbers and the text
	dc.SetPen(wxPen(f->m_Sep));
	dc.DrawLine(lx + lnw - 1, 0, lx + lnw - 1, cs.GetHeight());
	dc.DrawLine(rx + lnw - 1, 0, rx + lnw - 1, cs.GetHeight());

	// gutter: bands joining the hunks, merge buttons
	// 中間欄：連接兩側區段的色帶，以及合併按鈕
	dc.SetBrush(wxBrush(Mix(f->m_Bg, f->m_Sep, 0.25)));
	dc.SetPen(*wxTRANSPARENT_PEN);
	dc.DrawRectangle(gx, 0, rx - gx, cs.GetHeight());
	for (size_t h = 0; h < f->m_Hunks.size(); ++h)
	{
		const Hunk& hk = f->m_Hunks[h];
		const int r0 = f->m_HunkRow[h];
		const int rows = std::max(hk.an, hk.bn);
		if (r0 + rows < top || r0 > top + vis)
			continue;
		const int y0 = (r0 - top) * m_RowH;
		const int y1 = y0 + rows * m_RowH;
		wxColour c = (hk.an == 0)? f->m_Ins: (hk.bn == 0)? f->m_Del: f->m_Chg;
		// the band narrows to the side that has no lines
		// 沒有內容的一側，色帶收窄成一條線
		const int ly1 = y0 + std::max(1, hk.an) * m_RowH, ry1 = y0 + std::max(1, hk.bn) * m_RowH;
		wxPoint pts[4] = { wxPoint(gx, y0), wxPoint(rx, y0),
		                   wxPoint(rx, hk.bn? ry1: y0 + 3), wxPoint(gx, hk.an? ly1: y0 + 3) };
		dc.SetBrush(wxBrush(c));
		dc.SetPen(wxPen(Mix(c, f->m_Fg, 0.25)));
		dc.DrawPolygon(4, pts);
		(void)y1;

		// buttons: copy to the right / to the left
		// 按鈕：複製到右側／複製到左側
		const int by = y0 + 2, bh = m_RowH - 4, bw = 20;
		if (f->m_Side[1].editable)
		{
			wxRect b(gx + 4, by, bw, bh);
			dc.SetBrush(wxBrush(f->m_Accent));
			dc.SetPen(*wxTRANSPARENT_PEN);
			dc.DrawRoundedRectangle(b, 3);
			int cy = b.y + b.height / 2;
			wxPoint tri[3] = { wxPoint(b.x + 6, cy - 4), wxPoint(b.x + 14, cy), wxPoint(b.x + 6, cy + 4) };
			dc.SetBrush(*wxWHITE_BRUSH);
			dc.DrawPolygon(3, tri);
		}
		if (f->m_Side[0].editable)
		{
			wxRect b(rx - 4 - bw, by, bw, bh);
			dc.SetBrush(wxBrush(f->m_Accent));
			dc.SetPen(*wxTRANSPARENT_PEN);
			dc.DrawRoundedRectangle(b, 3);
			int cy = b.y + b.height / 2;
			wxPoint tri[3] = { wxPoint(b.x + 14, cy - 4), wxPoint(b.x + 6, cy), wxPoint(b.x + 14, cy + 4) };
			dc.SetBrush(*wxWHITE_BRUSH);
			dc.DrawPolygon(3, tri);
		}
	}

	// the current difference
	if (f->m_Current >= 0 && f->m_Current < (int)f->m_Hunks.size())
	{
		const Hunk& hk = f->m_Hunks[f->m_Current];
		const int r0 = f->m_HunkRow[f->m_Current];
		const int rows = std::max(1, std::max(hk.an, hk.bn));
		const int y0 = (r0 - top) * m_RowH;
		dc.SetBrush(*wxTRANSPARENT_BRUSH);
		dc.SetPen(wxPen(f->m_Accent, 2));
		dc.DrawRectangle(1, y0, mx - 2, rows * m_RowH + 1);
	}

	// overview of all the differences
	// 所有差異的總覽
	dc.SetBrush(wxBrush(Mix(f->m_Bg, f->m_Sep, 0.4)));
	dc.SetPen(*wxTRANSPARENT_PEN);
	dc.DrawRectangle(mx, 0, cs.GetWidth() - mx, cs.GetHeight());
	if (nrows > 0)
	{
		const double scale = (double)cs.GetHeight() / nrows;
		for (size_t h = 0; h < f->m_Hunks.size(); ++h)
		{
			const Hunk& hk = f->m_Hunks[h];
			wxColour c = (hk.an == 0)? f->m_Ins: (hk.bn == 0)? f->m_Del: f->m_Chg;
			dc.SetBrush(wxBrush(Mix(c, f->m_Fg, 0.35)));
			int y = (int)(f->m_HunkRow[h] * scale);
			int hh = std::max(2, (int)(std::max(hk.an, hk.bn) * scale));
			dc.DrawRectangle(mx + 2, y, cs.GetWidth() - mx - 4, hh);
		}
		dc.SetBrush(*wxTRANSPARENT_BRUSH);
		dc.SetPen(wxPen(f->m_NumFg));
		dc.DrawRectangle(mx, (int)(top * scale), cs.GetWidth() - mx, std::max(3, (int)(vis * scale)));
	}
}

bool DiffView::HitButton(int mx, int my, int& hunk, bool& toRight) const
{
	int lnw, panew, gx, rx, mapx;
	Layout(lnw, panew, gx, rx, mapx);
	if (mx < gx || mx >= rx)
		return false;
	const int row = TopRow() + my / m_RowH;
	for (size_t h = 0; h < m_Frame->m_Hunks.size(); ++h)
	{
		if (m_Frame->m_HunkRow[h] != row)
			continue;
		const int bw = 20;
		if (mx >= gx + 4 && mx < gx + 4 + bw && m_Frame->m_Side[1].editable)
		{
			hunk = (int)h; toRight = true;
			return true;
		}
		if (mx >= rx - 4 - bw && mx < rx - 4 && m_Frame->m_Side[0].editable)
		{
			hunk = (int)h; toRight = false;
			return true;
		}
	}
	return false;
}

/// Click: merge button, or jump in the overview. 點擊：合併按鈕，或在總覽列中跳到該處。
void DiffView::OnLeftDown(wxMouseEvent& evt)
{
	SetFocus();
	int lnw, panew, gx, rx, mapx;
	Layout(lnw, panew, gx, rx, mapx);
	if (evt.GetX() >= mapx)
	{
		// click in the overview: show that place
		// 點擊總覽列：捲動到該位置
		const int nrows = (int)m_Frame->m_Rows.size();
		int row = (int)((double)evt.GetY() / std::max(1, GetClientSize().GetHeight()) * nrows);
		ScrollToRow(row - VisibleRows() / 2);
		return;
	}
	int hunk;
	bool toRight;
	if (HitButton(evt.GetX(), evt.GetY(), hunk, toRight))
	{
		m_Frame->Merge(hunk, toRight);
		return;
	}
	evt.Skip();
}

void DiffView::OnMotion(wxMouseEvent& evt)
{
	int hunk;
	bool toRight;
	bool hit = HitButton(evt.GetX(), evt.GetY(), hunk, toRight);
	SetCursor(hit? wxCursor(wxCURSOR_HAND): wxNullCursor);
	if (hit)
		SetToolTip(toRight? _("Copy this block to the right"): _("Copy this block to the left"));
	else
		UnsetToolTip();
	evt.Skip();
}

/// Keyboard scrolling: arrows, Page Up/Down, Home, End; other keys go to the frame (menu accelerators).
/// 鍵盤捲動：方向鍵、Page Up/Down、Home、End；其他按鍵交給視窗處理（選單快速鍵）。
void DiffView::OnKeyDown(wxKeyEvent& evt)
{
	int x, y;
	GetViewStart(&x, &y);
	switch (evt.GetKeyCode())
	{
	case WXK_UP:       Scroll(x, std::max(0, y - 1)); break;
	case WXK_DOWN:     Scroll(x, y + 1); break;
	case WXK_PAGEUP:   Scroll(x, std::max(0, y - VisibleRows())); break;
	case WXK_PAGEDOWN: Scroll(x, y + VisibleRows()); break;
	case WXK_HOME:     Scroll(0, 0); break;
	case WXK_END:      Scroll(x, (int)m_Frame->m_Rows.size()); break;
	case WXK_LEFT:     Scroll(std::max(0, x - 4), y); break;
	case WXK_RIGHT:    Scroll(x + 4, y); break;
	default: evt.Skip(); return;
	}
	Refresh();
}

// ===========================================================================
// CompareFrame

/// Compare two open documents. 比較兩份已開啟的文件。
CompareFrame::CompareFrame(wxWindow* parent, MadEdit* left, MadEdit* right)
	: m_Complete(true), m_Current(-1), m_MaxChars(0), m_PatchMode(false), m_PatchIndex(0)
{
	m_Side[0].LoadFromEditor(left);
	m_Side[1].LoadFromEditor(right);
	Create(parent, wxString::Format(_("Compare: %s - %s"), wxFileName(m_Side[0].title).GetFullName().c_str(),
	                                wxFileName(m_Side[1].title).GetFullName().c_str()), false);
	Recompare();
	GoHunk(+1);
}

/// View a patch: one file at a time, chosen in a list. 檢視 patch：一次一個檔案，從清單中選擇。
CompareFrame::CompareFrame(wxWindow* parent, const std::vector<PatchFile>& files, const wxString& patchPath)
	: m_Complete(true), m_Current(-1), m_MaxChars(0), m_PatchMode(true), m_PatchFiles(files),
	  m_PatchPath(patchPath), m_PatchIndex(0)
{
	Create(parent, wxString::Format(_("View Patch: %s"), wxFileName(patchPath).GetFullName().c_str()), true);
	LoadPatchFile(0);
}

/// Build the toolbar row, the titles, the view and the status line. 建立工具列、標題、檢視區與狀態列。
void CompareFrame::Create(wxWindow* parent, const wxString& title, bool patchMode)
{
	wxFrame::Create(parent, wxID_ANY, title, wxDefaultPosition, wxSize(1100, 700),
	                wxDEFAULT_FRAME_STYLE | wxFRAME_FLOAT_ON_PARENT);
	SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));

	wxPanel* panel = new wxPanel(this);
	wxBoxSizer* top = new wxBoxSizer(wxVERTICAL);
	wxBoxSizer* bar = new wxBoxSizer(wxHORIZONTAL);

	m_FileChoice = nullptr;
	if (patchMode)
	{
		m_FileChoice = new wxChoice(panel, ID_FILECHOICE);
		for (size_t i = 0; i < m_PatchFiles.size(); ++i)
			m_FileChoice->Append(m_PatchFiles[i].IsNewFile()? m_PatchFiles[i].newPath: m_PatchFiles[i].oldPath);
		m_FileChoice->SetSelection(0);
		bar->Add(m_FileChoice, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
	}
	bar->Add(new wxButton(panel, ID_PREV, _("Previous Difference")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 2);
	bar->Add(new wxButton(panel, ID_NEXT, _("Next Difference")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	m_IgnoreWS = new wxCheckBox(panel, ID_IGNORE_WS, _("Ignore White Space"));
	m_IgnoreCase = new wxCheckBox(panel, ID_IGNORE_CASE, _("Ignore Case"));
	bar->Add(m_IgnoreWS, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
	bar->Add(m_IgnoreCase, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	if (!patchMode)
		bar->Add(new wxButton(panel, ID_REFRESH, _("Compare Again")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 2);
	bar->Add(new wxButton(panel, ID_UNDO_MERGE, _("Undo Merge")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	bar->Add(new wxButton(panel, ID_SAVE_LEFT, patchMode? _("Save Original"): _("Save Left")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 2);
	if (!patchMode)
		bar->Add(new wxButton(panel, ID_SAVE_RIGHT, _("Save Right")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	if (!patchMode)
		bar->Add(new wxButton(panel, ID_EXPORT, _("Export Patch...")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
	m_Status = new wxStaticText(panel, wxID_ANY, wxEmptyString);
	bar->Add(m_Status, 1, wxALIGN_CENTER_VERTICAL | wxLEFT, 4);
	top->Add(bar, 0, wxEXPAND | wxALL, 4);

	wxBoxSizer* titles = new wxBoxSizer(wxHORIZONTAL);
	m_TitleL = new wxStaticText(panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_START);
	m_TitleR = new wxStaticText(panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_START);
	titles->Add(m_TitleL, 1, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 6);
	titles->AddSpacer(40);
	titles->Add(m_TitleR, 1, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 6);
	top->Add(titles, 0, wxEXPAND | wxBOTTOM, 3);

	m_View = new DiffView(this, panel);
	top->Add(m_View, 1, wxEXPAND);
	panel->SetSizer(top);

	UpdateColors();

	wxAcceleratorEntry acc[5];
	acc[0].Set(wxACCEL_ALT, WXK_DOWN, ID_NEXT);
	acc[1].Set(wxACCEL_ALT, WXK_UP, ID_PREV);
	acc[2].Set(wxACCEL_NORMAL, WXK_F8, ID_NEXT);
	acc[3].Set(wxACCEL_SHIFT, WXK_F8, ID_PREV);
	acc[4].Set(wxACCEL_CTRL, (int)'Z', ID_UNDO_MERGE);
	SetAcceleratorTable(wxAcceleratorTable(5, acc));

	if (parent)
		CentreOnParent();
}

void CompareFrame::UpdateColors()
{
	// the colors of the editor (follows the color scheme, e.g. Dark)
	// 使用編輯器的顏色（跟隨配色方案，例如 Dark）
	MadEdit* e = g_active_wxmedit;
	if (m_Side[0].edit != nullptr && IsEditorOpen(m_Side[0].edit))
		e = m_Side[0].edit;
	m_Bg = *wxWHITE;
	m_Fg = *wxBLACK;
	if (e != nullptr && e->GetSyntax() != nullptr)
	{
		MadAttributes* text = e->GetSyntax()->GetAttributes(aeText);
		m_Bg = text->bgcolor;
		m_Fg = text->color;
	}
	if (!m_Bg.IsOk()) m_Bg = *wxWHITE;
	if (!m_Fg.IsOk()) m_Fg = *wxBLACK;
	const bool dark = (m_Bg.Red() * 299 + m_Bg.Green() * 587 + m_Bg.Blue() * 114) / 1000 < 128;
	m_NumFg = Mix(m_Bg, m_Fg, 0.45);
	m_Sep = Mix(m_Bg, m_Fg, 0.25);
	if (dark)
	{
		m_Filler = Mix(m_Bg, wxColour(0x80, 0x80, 0x80), 0.12);
		m_Ins = Mix(m_Bg, wxColour(0x34, 0xD3, 0x99), 0.22);
		m_Del = Mix(m_Bg, wxColour(0xFB, 0x71, 0x85), 0.22);
		m_Chg = Mix(m_Bg, wxColour(0x3B, 0x82, 0xF6), 0.33);
		m_InlineChg = Mix(m_Bg, wxColour(0x3B, 0x82, 0xF6), 0.68);
		m_Accent = wxColour(0x3B, 0x82, 0xF6);
	}
	else
	{
		m_Filler = Mix(m_Bg, wxColour(0x80, 0x80, 0x80), 0.12);
		m_Ins = Mix(m_Bg, wxColour(0x34, 0xD3, 0x99), 0.25);
		m_Del = Mix(m_Bg, wxColour(0xFB, 0x71, 0x85), 0.25);
		m_Chg = Mix(m_Bg, wxColour(0x3B, 0x82, 0xF6), 0.18);
		m_InlineChg = Mix(m_Bg, wxColour(0x3B, 0x82, 0xF6), 0.42);
		m_Accent = wxColour(0x25, 0x63, 0xEB);
	}
}

void CompareFrame::LoadPatchFile(int idx)
{
	m_PatchIndex = idx;
	const PatchFile& pf = m_PatchFiles[idx];
	m_Undo.clear();
	m_Side[0] = DiffSide();
	m_Side[1] = DiffSide();

	// find the original file: next to the patch, or in the folder of the
	// current document; the a/ b/ prefixes and leading folders are dropped
	// 尋找原始檔案：在 patch 所在目錄，或目前文件所在目錄；會去掉 a/ b/ 前綴
	// 以及前面的目錄層級後再找
	wxString target;
	if (!pf.IsNewFile())
	{
		wxArrayString bases;
		bases.Add(wxFileName(m_PatchPath).GetPath());
		if (g_active_wxmedit != nullptr && !g_active_wxmedit->GetFileName().IsEmpty())
			bases.Add(wxFileName(g_active_wxmedit->GetFileName()).GetPath());
		bases.Add(wxGetCwd());
		wxString paths[2] = { pf.oldPath, pf.newPath };
		for (int pi = 0; pi < 2 && target.IsEmpty(); ++pi)
		{
			wxString p = paths[pi];
			if (p == wxT("/dev/null"))
				continue;
			if (wxFileName(p).IsAbsolute() && wxFileExists(p)) { target = p; break; }
			wxString rest = p;
			for (int strip = 0; strip < 4 && target.IsEmpty() && !rest.IsEmpty(); ++strip)
			{
				for (size_t b = 0; b < bases.size(); ++b)
				{
					wxFileName fn(bases[b] + wxFileName::GetPathSeparator() + rest);
					fn.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
					if (fn.FileExists()) { target = fn.GetFullPath(); break; }
				}
				int slash = rest.Find(wxT('/'));
				if (slash == wxNOT_FOUND) break;
				rest = rest.Mid(slash + 1);
			}
		}
	}

	MadEdit* edit = nullptr;
	if (!target.IsEmpty())
	{
		int id;
		edit = g_MainFrame->GetEditByFileName(target, id);
		if (edit == nullptr)
		{
			g_MainFrame->OpenFile(target, true);
			edit = g_MainFrame->GetEditByFileName(target, id);
		}
	}

	wxString status;
	if (edit != nullptr)
	{
		m_Side[0].LoadFromEditor(edit);
		m_Side[1].lines = m_Side[0].lines;
		m_Side[1].newline = m_Side[0].newline;
		m_Side[1].eol = m_Side[0].eol;
		m_Side[1].bom = m_Side[0].bom;
		ApplyResult res = ApplyPatch(pf, m_Side[1].lines, m_Side[1].eol);
		m_Side[1].title = _("Patched (not saved)");
		m_Side[1].editable = false;
		if (!res.failed.empty())
			status = wxString::Format(_("%d of %d hunks cannot be applied"), (int)res.failed.size(), (int)pf.hunks.size());
	}
	else
	{
		std::vector<bool> sep;
		PatchFragments(pf, m_Side[0].lines, m_Side[1].lines, sep);
		m_Side[0].title = pf.IsNewFile()? wxString(_("(new file)")): wxString::Format(_("%s (not found: parts in the patch only)"), pf.oldPath.c_str());
		m_Side[1].title = pf.newPath;
		m_Side[0].editable = m_Side[1].editable = false;
	}
	m_PatchWarning = status;
	m_Status->SetToolTip(status);
	Recompare();
	m_Current = -1;
	GoHunk(+1);
}

void CompareFrame::UpdateTitles()
{
	m_TitleL->SetLabel((m_Side[0].dirty? wxT("* "): wxT("")) + m_Side[0].title);
	m_TitleR->SetLabel((m_Side[1].dirty? wxT("* "): wxT("")) + m_Side[1].title);
	m_TitleL->SetToolTip(m_Side[0].title);
	m_TitleR->SetToolTip(m_Side[1].title);
}

void CompareFrame::UpdateStatus()
{
	wxString s;
	if (m_Hunks.empty())
		s = _("No differences");
	else if (m_Current >= 0)
		s = wxString::Format(_("Difference %d of %d"), m_Current + 1, (int)m_Hunks.size());
	else
		s = wxString::Format(_("%d differences"), (int)m_Hunks.size());
	if (!m_Complete)
		s += wxT("  ") + wxString(_("(too many differences: some blocks are larger than necessary)"));
	if (!m_PatchWarning.IsEmpty())
		s += wxT("  ") + m_PatchWarning;
	m_Status->SetLabel(s);
}

/**
 * Rows: equal lines are paired; a hunk takes max(an, bn) rows and the
 * shorter side gets filler rows (-1).
 * 顯示列：相同的行兩兩配對；每個區段佔 max(an, bn) 列，較短的一側以填補列（-1）補齊。
 */
void CompareFrame::Recompare()
{
	wxBusyCursor busy;
	m_Opt.ignoreWhitespace = m_IgnoreWS->GetValue();
	m_Opt.ignoreCase = m_IgnoreCase->GetValue();
	m_Hunks = DiffLines(m_Side[0].lines, m_Side[1].lines, m_Opt, &m_Complete);
	m_Inline.clear();

	m_Rows.clear();
	m_HunkRow.clear();
	int i = 0, j = 0;
	for (size_t h = 0; h <= m_Hunks.size(); ++h)
	{
		int ea = (h < m_Hunks.size())? m_Hunks[h].a0: (int)m_Side[0].lines.size();
		while (i < ea) m_Rows.push_back(Row(i++, j++, ROW_EQUAL));
		if (h == m_Hunks.size())
			break;
		const Hunk& hk = m_Hunks[h];
		m_HunkRow.push_back((int)m_Rows.size());
		const int n = std::max(hk.an, hk.bn);
		for (int k = 0; k < n; ++k)
			m_Rows.push_back(Row(k < hk.an? hk.a0 + k: -1, k < hk.bn? hk.b0 + k: -1, (int)h));
		i = hk.a0 + hk.an;
		j = hk.b0 + hk.bn;
	}

	m_MaxChars = 0;
	for (int s = 0; s < 2; ++s)
		for (size_t k = 0; k < m_Side[s].lines.size(); ++k)
		{
			const wxString& l = m_Side[s].lines[k];
			if ((int)l.length() * 2 > m_MaxChars) // the width is at most twice the length (wide chars)...
				m_MaxChars = std::max(m_MaxChars, m_View->TextWidthChars(l)); // ...or tabs
			else if (l.Find(wxT('\t')) != wxNOT_FOUND)
				m_MaxChars = std::max(m_MaxChars, m_View->TextWidthChars(l));
		}

	if (m_Current >= (int)m_Hunks.size())
		m_Current = (int)m_Hunks.size() - 1;
	UpdateTitles();
	UpdateStatus();
	m_View->UpdateLayout();
}

const std::vector<bool>* CompareFrame::InlineChanges(int row, bool right)
{
	std::map<int, std::pair<std::vector<bool>, std::vector<bool> > >::iterator it = m_Inline.find(row);
	if (it == m_Inline.end())
	{
		const Row& r = m_Rows[row];
		std::pair<std::vector<bool>, std::vector<bool> > p;
		DiffChars(m_Side[0].lines[r.l], m_Side[1].lines[r.r], p.first, p.second);
		// a line that changed completely: no inline highlight (the line color says it)
		// 整行都不同時不標示行內差異（整行的顏色已足以表示）
		bool alla = std::find(p.first.begin(), p.first.end(), false) == p.first.end();
		bool allb = std::find(p.second.begin(), p.second.end(), false) == p.second.end();
		if (alla && allb) { p.first.clear(); p.second.clear(); }
		it = m_Inline.insert(std::make_pair(row, p)).first;
	}
	return right? &it->second.second: &it->second.first;
}

void CompareFrame::Merge(int hunk, bool toRight)
{
	if (hunk < 0 || hunk >= (int)m_Hunks.size())
		return;
	DiffSide& dst = m_Side[toRight? 1: 0];
	if (!dst.editable)
		return;

	UndoState u;
	u.l = m_Side[0].lines; u.r = m_Side[1].lines;
	u.dl = m_Side[0].dirty; u.dr = m_Side[1].dirty;
	m_Undo.push_back(u);

	const Hunk hk = m_Hunks[hunk];
	std::vector<wxString>& d = dst.lines;
	const std::vector<wxString>& s = m_Side[toRight? 0: 1].lines;
	const int d0 = toRight? hk.b0: hk.a0, dn = toRight? hk.bn: hk.an;
	const int s0 = toRight? hk.a0: hk.b0, sn = toRight? hk.an: hk.bn;
	d.erase(d.begin() + d0, d.begin() + d0 + dn);
	d.insert(d.begin() + d0, s.begin() + s0, s.begin() + s0 + sn);
	dst.dirty = true;

	const int row = m_HunkRow[hunk];
	Recompare();
	// the next difference after this one
	// 移到此處之後的下一個差異
	m_Current = -1;
	for (size_t h = 0; h < m_HunkRow.size(); ++h)
		if (m_HunkRow[h] >= row) { m_Current = (int)h; break; }
	UpdateStatus();
	m_View->Refresh();
}

void CompareFrame::GoHunk(int dir)
{
	if (m_Hunks.empty())
	{
		m_Current = -1;
		UpdateStatus();
		return;
	}
	int cur = m_Current;
	if (cur < 0)
	{
		// from the visible area: the first difference below its top (or the last one above)
		// 從可見區域開始：取頂端以下的第一個差異（往上時取上方的最後一個）
		const int top = m_View->TopRow();
		cur = (int)m_Hunks.size() - 1;
		for (size_t h = 0; h < m_HunkRow.size(); ++h)
			if (m_HunkRow[h] >= top) { cur = (int)h; break; }
		if (dir < 0 && m_HunkRow[cur] >= top && cur > 0)
			--cur;
	}
	else
	{
		cur += dir;
		if (cur < 0) cur = 0;
		if (cur >= (int)m_Hunks.size()) cur = (int)m_Hunks.size() - 1;
	}
	m_Current = cur;
	m_View->ScrollToRow(m_HunkRow[cur] - m_View->VisibleRows() / 4);
	UpdateStatus();
}

void CompareFrame::OnOption(wxCommandEvent&)
{
	m_Current = -1;
	Recompare();
}

void CompareFrame::OnRefresh(wxCommandEvent&)
{
	// reload both documents (they may have been edited meanwhile)
	// 重新載入兩份文件（這段期間它們可能已被編輯）
	if ((m_Side[0].dirty || m_Side[1].dirty) &&
	    wxMessageBox(_("Discard the merges that are not saved?"), _("Compare Again"), wxYES_NO | wxICON_QUESTION, this) != wxYES)
		return;
	for (int s = 0; s < 2; ++s)
		if (m_Side[s].edit != nullptr && IsEditorOpen(m_Side[s].edit))
			m_Side[s].LoadFromEditor(m_Side[s].edit);
	m_Undo.clear();
	m_Current = -1;
	Recompare();
}

/// Undo the last merge. 復原上一次合併。
void CompareFrame::OnUndoMerge(wxCommandEvent&)
{
	if (m_Undo.empty())
		return;
	UndoState u = m_Undo.back();
	m_Undo.pop_back();
	m_Side[0].lines = u.l; m_Side[1].lines = u.r;
	m_Side[0].dirty = u.dl; m_Side[1].dirty = u.dr;
	Recompare();
}

bool CompareFrame::SaveSide(int s)
{
	DiffSide& side = m_Side[s];
	if (!side.editable || side.edit == nullptr)
		return false;
	if (!IsEditorOpen(side.edit))
	{
		wxMessageBox(wxString::Format(_("%s is not open any more."), side.title.c_str()), GetTitle(), wxOK | wxICON_WARNING, this);
		return false;
	}
	// into the document (one Undo step there), then the file
	// 先放回文件（在文件中為一個復原步驟），再存成檔案
	side.edit->SetText(side.GetText());
	int id = g_MainFrame->m_Notebook->GetPageIndex((InFrameWXMEdit*)side.edit);
	wxString title = (id >= 0)? g_MainFrame->m_Notebook->GetPageText(id): side.title;
	if (side.edit->Save(false, title, false) == wxID_CANCEL)
		return false;
	side.dirty = false;
	side.title = EditorTitle(side.edit);
	UpdateTitles();
	return true;
}

bool CompareFrame::AskSaveChanges()
{
	for (int s = 0; s < 2; ++s)
	{
		if (!m_Side[s].dirty)
			continue;
		int r = wxMessageBox(wxString::Format(_("Save the merges in %s?"), m_Side[s].title.c_str()), GetTitle(),
		                     wxYES_NO | wxCANCEL | wxICON_QUESTION, this);
		if (r == wxCANCEL)
			return false;
		if (r == wxYES && !SaveSide(s))
			return false;
	}
	return true;
}

/// Save the differences as a unified diff (.patch). 將差異儲存成 unified diff（.patch）。
void CompareFrame::OnExport(wxCommandEvent&)
{
	wxString la = m_Side[0].title, lb = m_Side[1].title;
	// git style names when the two files have the same name
	// 兩個檔名相同時，使用 git 風格的 a/ b/ 名稱
	if (wxFileName(la).GetFullName() == wxFileName(lb).GetFullName() && la != lb)
	{
		la = wxT("a/") + wxFileName(la).GetFullName();
		lb = wxT("b/") + wxFileName(lb).GetFullName();
	}
	Options o; // a patch has the exact differences
	wxString text = UnifiedDiff(m_Side[0].lines, m_Side[0].eol, la, m_Side[1].lines, m_Side[1].eol, lb, o);
	if (text.IsEmpty())
	{
		wxMessageBox(_("No differences"), _("Export Patch"), wxOK | wxICON_INFORMATION, this);
		return;
	}
	wxFileName def(m_Side[1].title);
	wxString name = def.GetName().IsEmpty()? wxString(wxT("changes")): def.GetName();
	wxFileDialog dlg(this, _("Export Patch"), def.GetPath(), name + wxT(".patch"),
	                 _("Patch files (*.patch;*.diff)|*.patch;*.diff|All files|*"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (dlg.ShowModal() != wxID_OK)
		return;
	wxFFile f(dlg.GetPath(), wxT("wb"));
	if (!f.IsOpened() || !f.Write(text, wxConvUTF8))
	{
		wxMessageBox(wxString::Format(_("Cannot write %s"), dlg.GetPath().c_str()), _("Export Patch"), wxOK | wxICON_ERROR, this);
		return;
	}
	m_Status->SetLabel(wxString::Format(_("Saved: %s"), dlg.GetPath().c_str()));
}

void CompareFrame::OnFileChoice(wxCommandEvent& evt)
{
	int idx = m_FileChoice->GetSelection();
	if (idx == m_PatchIndex)
		return;
	if (!AskSaveChanges())
	{
		m_FileChoice->SetSelection(m_PatchIndex);
		return;
	}
	LoadPatchFile(idx);
}

void CompareFrame::OnUpdateUI(wxUpdateUIEvent& evt)
{
	switch (evt.GetId())
	{
	case ID_UNDO_MERGE: evt.Enable(!m_Undo.empty()); break;
	case ID_SAVE_LEFT:  evt.Enable(m_Side[0].editable && m_Side[0].dirty); break;
	case ID_SAVE_RIGHT: evt.Enable(m_Side[1].editable && m_Side[1].dirty); break;
	case ID_PREV:       evt.Enable(!m_Hunks.empty() && m_Current != 0); break;
	case ID_NEXT:       evt.Enable(!m_Hunks.empty() && m_Current != (int)m_Hunks.size() - 1); break;
	case ID_EXPORT:     evt.Enable(!m_Hunks.empty()); break;
	}
}

/// Ask to save merged sides before closing. 關閉前詢問是否儲存已合併的一側。
void CompareFrame::OnClose(wxCloseEvent& evt)
{
	if (evt.CanVeto() && !AskSaveChanges())
	{
		evt.Veto();
		return;
	}
	Destroy();
}

// ===========================================================================
// choosing the documents

/**
 * @brief Tools > Compare Files dialog: for each side an open document or a file.
 *        「比較檔案」對話盒：每一側可選擇已開啟的文件或檔案。
 */
class CompareFilesDialog : public wxDialog
{
public:
	CompareFilesDialog(wxWindow* parent)
		: wxDialog(parent, wxID_ANY, _("Compare Files"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
	{
		int count = int(g_MainFrame->m_Notebook->GetPageCount());
		int active = -1;
		for (int id = 0; id < count; ++id)
		{
			MadEdit* e = (InFrameWXMEdit*)g_MainFrame->m_Notebook->GetPage(id);
			m_Edits.push_back(e);
			m_Names.Add(EditorTitle(e));
			if (e == (MadEdit*)g_active_wxmedit) active = id;
		}

		wxBoxSizer* top = new wxBoxSizer(wxVERTICAL);
		wxFlexGridSizer* grid = new wxFlexGridSizer(3, 6, 6);
		grid->AddGrowableCol(1, 1);
		const wxString labels[2] = { _("Left (original):"), _("Right (changed):") };
		for (int s = 0; s < 2; ++s)
		{
			grid->Add(new wxStaticText(this, wxID_ANY, labels[s]), 0, wxALIGN_CENTER_VERTICAL);
			m_Combo[s] = new wxComboBox(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(520, -1), m_Names);
			grid->Add(m_Combo[s], 1, wxEXPAND);
			wxButton* b = new wxButton(this, wxID_HIGHEST + 3200 + s, _("Browse..."));
			b->Bind(wxEVT_BUTTON, &CompareFilesDialog::OnBrowse, this);
			grid->Add(b, 0);
		}
		// left: the current document; right: the next one
		// 左側：目前的文件；右側：下一份文件
		if (active >= 0)
		{
			m_Combo[0]->SetSelection(active);
			if (count > 1)
				m_Combo[1]->SetSelection((active + 1) % count);
		}
		top->Add(new wxStaticText(this, wxID_ANY, _("Choose an open document or type the path of a file:")), 0, wxALL, 8);
		top->Add(grid, 1, wxEXPAND | wxLEFT | wxRIGHT, 8);
		top->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 8);
		SetSizerAndFit(top);
		CentreOnParent();
	}

	// the document of a side (opened if it is a file); nullptr if none
	// 取得某一側的文件（若選的是檔案則先開啟）；沒有時傳回 nullptr
	MadEdit* GetEdit(int s)
	{
		int sel = m_Combo[s]->GetSelection();
		wxString v = m_Combo[s]->GetValue();
		if (sel >= 0 && sel < (int)m_Edits.size() && v == m_Names[sel] && IsEditorOpen(m_Edits[sel]))
			return m_Edits[sel];
		for (size_t i = 0; i < m_Names.size(); ++i)
			if (v == m_Names[i] && IsEditorOpen(m_Edits[i]))
				return m_Edits[i];
		v.Trim(true).Trim(false);
		if (v.IsEmpty() || !wxFileExists(v))
			return nullptr;
		int id;
		MadEdit* e = g_MainFrame->GetEditByFileName(v, id);
		if (e == nullptr)
		{
			g_MainFrame->OpenFile(v, true);
			e = g_MainFrame->GetEditByFileName(v, id);
		}
		return e;
	}

	wxString GetValue(int s) const { return m_Combo[s]->GetValue(); }

private:
	void OnBrowse(wxCommandEvent& evt)
	{
		int s = evt.GetId() - (wxID_HIGHEST + 3200);
		wxString dir;
		if (g_active_wxmedit != nullptr && !g_active_wxmedit->GetFileName().IsEmpty())
			dir = wxFileName(g_active_wxmedit->GetFileName()).GetPath();
		wxFileDialog dlg(this, _("Compare Files"), dir, wxEmptyString, wxT("*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
		if (dlg.ShowModal() == wxID_OK)
			m_Combo[s]->SetValue(dlg.GetPath());
	}

	wxComboBox* m_Combo[2];
	std::vector<MadEdit*> m_Edits;
	wxArrayString m_Names;
};

/// Read a patch file: UTF-8 / UTF-16 with BOM, UTF-8, else the local encoding.
/// 讀取 patch 檔：帶 BOM 的 UTF-8／UTF-16、UTF-8，否則使用本地編碼。
wxString ReadTextFile(const wxString& path, bool& ok)
{
	wxString text;
	wxFFile f(path, wxT("rb"));
	ok = f.IsOpened() && f.ReadAll(&text, wxConvAuto());
	if (ok && text.IsEmpty() && f.Length() > 0)
	{
		// not UTF-8/UTF-16: the local encoding
		// 不是 UTF-8／UTF-16：使用本地編碼
		f.Seek(0);
		ok = f.ReadAll(&text, *wxConvCurrent);
	}
	return text;
}

/// File dialog filter for patch files. 檔案對話盒的 patch 檔案過濾條件。
wxString PatchFilter()
{
	return _("Patch files (*.patch;*.diff)|*.patch;*.diff|All files|*");
}

} // anonymous namespace

// ===========================================================================

void ShowCompareFilesDialog(wxWindow* parent)
{
	CompareFilesDialog dlg(parent);
	while (dlg.ShowModal() == wxID_OK)
	{
		MadEdit* l = dlg.GetEdit(0);
		MadEdit* r = dlg.GetEdit(1);
		wxString err;
		if (l == nullptr)
			err = wxString::Format(_("Cannot open %s"), dlg.GetValue(0).c_str());
		else if (r == nullptr)
			err = wxString::Format(_("Cannot open %s"), dlg.GetValue(1).c_str());
		else if (l == r)
			err = _("Choose two different documents.");
		if (!err.IsEmpty())
		{
			wxMessageBox(err, _("Compare Files"), wxOK | wxICON_WARNING, &dlg);
			continue;
		}
		CompareFrame* f = new CompareFrame(parent, l, r);
		f->Show();
		return;
	}
}

void ApplyPatchFile(wxWindow* parent)
{
	wxString dir;
	if (g_active_wxmedit != nullptr && !g_active_wxmedit->GetFileName().IsEmpty())
		dir = wxFileName(g_active_wxmedit->GetFileName()).GetPath();
	wxFileDialog dlg(parent, _("Apply Patch"), dir, wxEmptyString, PatchFilter(), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (dlg.ShowModal() != wxID_OK)
		return;
	const wxString patchPath = dlg.GetPath();
	bool ok;
	wxString text = ReadTextFile(patchPath, ok);
	std::vector<PatchFile> files = ok? ParsePatch(text): std::vector<PatchFile>();
	if (files.empty())
	{
		wxMessageBox(_("No unified diff (diff -u, git diff) was found in this file."), _("Apply Patch"), wxOK | wxICON_WARNING, parent);
		return;
	}

	MadEdit* active = g_active_wxmedit;
	wxString report;
	for (size_t fi = 0; fi < files.size(); ++fi)
	{
		const PatchFile& pf = files[fi];
		const wxString name = pf.IsNewFile()? pf.newPath: pf.oldPath;
		if (pf.IsDeletedFile())
		{
			report << name << wxT(": ") << _("deleted by the patch, skipped") << wxT("\n");
			continue;
		}

		// the target: a file named in the patch (relative to the patch, the
		// current document or the current folder), else the current document
		// 套用目標：patch 中列出的檔案（相對於 patch、目前文件或目前目錄），
		// 否則為目前的文件
		wxString target;
		wxArrayString bases;
		bases.Add(wxFileName(patchPath).GetPath());
		if (active != nullptr && IsEditorOpen(active) && !active->GetFileName().IsEmpty())
			bases.Add(wxFileName(active->GetFileName()).GetPath());
		bases.Add(wxGetCwd());
		wxString paths[2] = { pf.oldPath, pf.newPath };
		for (int pi = 0; pi < 2 && target.IsEmpty(); ++pi)
		{
			wxString p = paths[pi];
			if (p == wxT("/dev/null")) continue;
			if (wxFileName(p).IsAbsolute() && wxFileExists(p)) { target = p; break; }
			wxString rest = p;
			for (int strip = 0; strip < 4 && target.IsEmpty() && !rest.IsEmpty(); ++strip)
			{
				for (size_t b = 0; b < bases.size(); ++b)
				{
					wxFileName fn(bases[b] + wxFileName::GetPathSeparator() + rest);
					fn.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
					if (fn.FileExists()) { target = fn.GetFullPath(); break; }
				}
				int slash = rest.Find(wxT('/'));
				if (slash == wxNOT_FOUND) break;
				rest = rest.Mid(slash + 1);
			}
		}

		MadEdit* edit = nullptr;
		int id;
		if (!target.IsEmpty())
		{
			edit = g_MainFrame->GetEditByFileName(target, id);
			if (edit == nullptr)
			{
				g_MainFrame->OpenFile(target, true);
				edit = g_MainFrame->GetEditByFileName(target, id);
			}
		}
		else if (pf.IsNewFile())
		{
			// a new file: a new document named as in the patch
			// 新檔案：建立一份以 patch 中名稱命名的新文件
			wxString p = pf.newPath;
			if (p.StartsWith(wxT("b/"))) p = p.Mid(2);
			wxFileName fn(wxFileName(patchPath).GetPath() + wxFileName::GetPathSeparator() + p);
			fn.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
			g_MainFrame->OpenFile(fn.GetFullPath(), false);
			edit = g_MainFrame->GetEditByFileName(fn.GetFullPath(), id);
			if (edit == nullptr) edit = g_active_wxmedit;
		}
		else if (active != nullptr && IsEditorOpen(active))
		{
			int r = wxMessageBox(wxString::Format(_("%s was not found.\nApply this part of the patch to the current document %s?"),
			                                      name.c_str(), EditorTitle(active).c_str()),
			                     _("Apply Patch"), wxYES_NO | wxCANCEL | wxICON_QUESTION, parent);
			if (r == wxCANCEL) break;
			if (r == wxYES) edit = active;
		}
		if (edit == nullptr)
		{
			wxFileDialog fd(parent, wxString::Format(_("Where is %s?"), name.c_str()), wxFileName(patchPath).GetPath(),
			                wxFileName(name).GetFullName(), wxT("*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
			if (fd.ShowModal() == wxID_OK)
			{
				edit = g_MainFrame->GetEditByFileName(fd.GetPath(), id);
				if (edit == nullptr)
				{
					g_MainFrame->OpenFile(fd.GetPath(), true);
					edit = g_MainFrame->GetEditByFileName(fd.GetPath(), id);
				}
			}
		}
		if (edit == nullptr)
		{
			report << name << wxT(": ") << _("skipped") << wxT("\n");
			continue;
		}
		if (edit->IsReadOnly())
		{
			report << EditorTitle(edit) << wxT(": ") << _("read-only, skipped") << wxT("\n");
			continue;
		}

		DiffSide side;
		side.LoadFromEditor(edit);
		ApplyResult res = ApplyPatch(pf, side.lines, side.eol);
		if (res.applied > 0)
			edit->SetText(side.GetText());

		report << EditorTitle(edit) << wxT(": ")
		       << wxString::Format(_("%d of %d hunks applied"), res.applied, (int)pf.hunks.size()) << wxT("\n");
		int ai = 0;
		for (size_t h = 0; h < pf.hunks.size(); ++h)
		{
			bool failed = std::find(res.failed.begin(), res.failed.end(), (int)h) != res.failed.end();
			const PatchHunk& ph = pf.hunks[h];
			if (failed)
				report << wxT("    ") << wxString::Format(_("hunk %d (@@ -%d,%d +%d,%d @@): FAILED"),
				                                         (int)h + 1, ph.oldStart, ph.oldCount, ph.newStart, ph.newCount) << wxT("\n");
			else
			{
				int off = res.offsets[ai++];
				if (off != 0)
					report << wxT("    ") << wxString::Format(_("hunk %d applied at offset %+d lines"), (int)h + 1, off) << wxT("\n");
			}
		}
	}
	if (!report.IsEmpty())
		wxMessageBox(report + wxT("\n") + _("The changes are not saved yet: check them, then save (or Undo)."),
		             _("Apply Patch"), wxOK | wxICON_INFORMATION, parent);
}

void ViewPatchFile(wxWindow* parent)
{
	wxString dir;
	if (g_active_wxmedit != nullptr && !g_active_wxmedit->GetFileName().IsEmpty())
		dir = wxFileName(g_active_wxmedit->GetFileName()).GetPath();
	wxFileDialog dlg(parent, _("View Patch"), dir, wxEmptyString, PatchFilter(), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (dlg.ShowModal() != wxID_OK)
		return;
	bool ok;
	wxString text = ReadTextFile(dlg.GetPath(), ok);
	std::vector<PatchFile> files = ok? ParsePatch(text): std::vector<PatchFile>();
	if (files.empty())
	{
		wxMessageBox(_("No unified diff (diff -u, git diff) was found in this file."), _("View Patch"), wxOK | wxICON_WARNING, parent);
		return;
	}
	CompareFrame* f = new CompareFrame(parent, files, dlg.GetPath());
	f->Show();
}

} // namespace wxm
