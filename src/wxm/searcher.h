///////////////////////////////////////////////////////////////////////////////
// vim:         sw=4 ts=4
// Name:        wxm/searcher.h
// Description: wxMEdit Searching and Replacing Functions
// Copyright:   2013-2023  JiaYanwei   <wxmedit@gmail.com>
//              2005-2010  Alston Chen <madedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file searcher.h
 * @brief Find and replace in a document: plain text, regular expression
 *        (boost::xpressive) and hex byte searching.
 *        文件中的尋找與取代：一般文字、正規表示式（boost::xpressive）以及
 *        十六進位位元組搜尋。
 *
 * The searchers work directly on the buffer (MadLines) through iterators,
 * so the document is never copied into one big string.
 * 搜尋器透過迭代器直接在緩衝區（MadLines）上運作，因此不會把整份文件
 * 複製成一個大字串。
 */
#ifndef _WXM_SEARCHER_H_
#define _WXM_SEARCHER_H_

#include "../xm/cxx11.h"
#include "def.h"

#ifdef _MSC_VER
# pragma warning( push )
# pragma warning( disable : 4996 )
#endif
// disable 4996 {
#include <wx/string.h>
#include <wx/filefn.h>
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

#include <vector>
#include <string>

class MadEdit;
struct MadCaretPos;
struct UCIterator;

/// Result of a search: found, not found, or invalid expression. 搜尋結果：找到、找不到，或運算式錯誤。
enum MadSearchResult
{
	SR_EXPR_ERROR = -2, SR_YES = -1, SR_NO = 0
};

/// Result of replacing the current match and looking for the next one.
/// 取代目前符合項目並尋找下一個的結果。
enum MadReplaceResult
{
	RR_EXPR_ERROR = -1,
	RR_NREP_NNEXT = 0, // not replaced, not found next
	RR_REP_NNEXT = 1,  // replaced, not found next
	RR_NREP_NEXT = 2,  // not replaced, found next
	RR_REP_NEXT = 3    // replaced, found next
};

namespace wxm
{

	/**
	 * @brief Interface of the searchers. Positions are byte offsets in the
	 *        file; -1 means "use the default" (the caret, or the document
	 *        start / end). A successful search selects the match.
	 *        搜尋器的介面。位置為檔案中的位元組位移；-1 代表「使用預設值」
	 *        （插入點，或文件的開頭／結尾）。搜尋成功時會選取符合的文字。
	 */
	struct WXMSearcher
	{
		WXMSearcher(MadEdit* edit, bool use_regex): m_edit(edit), m_use_regex(use_regex)
			, m_case_sensitive(true), m_whole_word(false)
		{}
		virtual ~WXMSearcher() {}

		virtual void SetOption(bool case_sensitive, bool whole_word)
		{
			m_case_sensitive = case_sensitive;
			m_whole_word = whole_word;
		}

		/// Search forward in [rangeFrom, rangeTo] (default: from the caret to the end).
		/// 在 [rangeFrom, rangeTo] 中往後搜尋（預設：從插入點到文件結尾）。
		virtual MadSearchResult FindNext(const wxString& text,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) = 0;
		/// Search backward; here rangeFrom > rangeTo (default: from the caret to the start).
		/// 往前搜尋；此時 rangeFrom > rangeTo（預設：從插入點到文件開頭）。
		virtual MadSearchResult FindPrevious(const wxString& text,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) = 0;

		/// Replace the selection if it matches @p expr, then find the next match.
		/// 若選取的文字符合 @p expr 就加以取代，然後尋找下一個符合項目。
		virtual MadReplaceResult ReplaceOnce(const wxString& expr, const wxString& fmt,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) = 0;

		/// Replace all matches (one Undo step). @return the count or SR_EXPR_ERROR;
		/// @p pbegpos / @p pendpos receive the positions of the replaced texts.
		/// 取代所有符合項目（一個復原步驟）。傳回取代數量或 SR_EXPR_ERROR；
		/// @p pbegpos／@p pendpos 取得被取代文字的位置。
		virtual int ReplaceAll(const wxString& expr, const wxString& fmt,
			std::vector<wxFileOffset>* pbegpos = nullptr, std::vector<wxFileOffset>* pendpos = nullptr,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) = 0;

		/// Collect the positions of all matches (only the first if @p bFirstOnly).
		/// @return the count or SR_EXPR_ERROR.
		/// 收集所有符合項目的位置（若 @p bFirstOnly 則只找第一個）。傳回數量或 SR_EXPR_ERROR。
		virtual int FindAll(const wxString& expr, bool bFirstOnly,
			std::vector<wxFileOffset>* pbegpos, std::vector<wxFileOffset>* pendpos,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) = 0;

	protected:
		/// wxString (UTF-16 on Windows) to UCS-4. 將 wxString（Windows 上為 UTF-16）轉成 UCS-4。
		ucs4string from_wxString(const wxString& wxs);

		void AssignTextFileBegin(MadCaretPos& cp);
		void AssignHexFileBegin(MadCaretPos& cp);
		void AssignFileEnd(MadCaretPos& cp);
		void AssignCaretPos(wxFileOffset& pos, MadCaretPos& cp);

		MadEdit* m_edit;
		bool m_use_regex;
		bool m_case_sensitive;
		bool m_whole_word;
	};

	/**
	 * @brief Common code of the text searchers. A search runs between two caret
	 *        positions; the subclass prepares the pattern (SearchingPrepare)
	 *        and runs one search (DoSearch).
	 *        文字搜尋器的共用程式碼。搜尋在兩個插入點位置之間進行；由子類別
	 *        準備搜尋樣式（SearchingPrepare）並執行一次搜尋（DoSearch）。
	 */
	struct TextSearcher : public WXMSearcher
	{
		TextSearcher(MadEdit* edit, bool use_regex) : WXMSearcher(edit, use_regex) {}
	protected:
		virtual MadSearchResult FindNext(const wxString& hexstr,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;
		virtual MadSearchResult FindPrevious(const wxString& hexstr,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;
		virtual MadReplaceResult ReplaceOnce(const wxString& expr, const wxString& fmt,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;
		virtual int ReplaceAll(const wxString& expr, const wxString& fmt,
			std::vector<wxFileOffset>* pbegpos = nullptr, std::vector<wxFileOffset>* pendpos = nullptr,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;
		virtual int FindAll(const wxString& expr, bool bFirstOnly,
			std::vector<wxFileOffset>* pbegpos, std::vector<wxFileOffset>* pendpos,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;

		void UpdateWXMEditCaret(MadCaretPos& cp);
		void UpdateWXMEditCaret(wxFileOffset& pos, MadCaretPos& cp);

		virtual bool SearchingPrepare(const ucs4string& exprstr, const wxString& text) = 0;
		virtual bool DoSearch(bool& found, UCIterator& fbegin, UCIterator& fend,
			const UCIterator& start, const UCIterator& end, const ucs4string& exprstr) = 0;

		/// Search in [beginpos, endpos]; on success they are set to the match.
		/// 在 [beginpos, endpos] 中搜尋；成功時兩者設為符合文字的範圍。
		MadSearchResult Search(/*IN_OUT*/MadCaretPos& beginpos, /*IN_OUT*/MadCaretPos& endpos,
			const wxString& text);

		/// Build the replacement text of a match (regex: with $1... groups). 產生符合文字的取代內容（正規表示式可用 $1 等群組）。
		virtual MadSearchResult Replace(/*OUT*/ucs4string& out, const MadCaretPos& beginpos, const MadCaretPos& endpos,
			const wxString& expr, const wxString& fmt) = 0;

		bool IsDelimiterChar(ucs4_t uc);
		/// "Whole word": the chars around the match must be delimiters. 「全字拼寫須符合」：符合文字前後的字元必須是分隔字元。
		bool IsWordBoundary(UCIterator& ucit);
		bool IsWordBoundary(UCIterator ucit1, UCIterator ucit2);

		/// After an empty regex match, move on by one char so the search can't loop.
		/// 正規表示式符合空字串後，往後移一個字元，避免搜尋陷入無窮迴圈。
		bool NextRegexSearchingPos(MadCaretPos& cp, const wxString &expr);
	};

	/// Searching bytes given as hex text ("0D 0A"). 搜尋以十六進位文字（"0D 0A"）表示的位元組。
	struct HexSearcher: public WXMSearcher
	{
		HexSearcher(MadEdit* edit) : WXMSearcher(edit, false) {}
	private:
		MadSearchResult SearchHex(/*IN_OUT*/MadCaretPos& beginpos, /*IN_OUT*/MadCaretPos& endpos,
			const std::vector<wxByte>& hex);

		virtual MadSearchResult FindNext(const wxString& hexstr,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;
		virtual MadSearchResult FindPrevious(const wxString& hexstr,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;
		virtual MadReplaceResult ReplaceOnce(const wxString& expr, const wxString& fmt,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;
		virtual int ReplaceAll(const wxString& expr, const wxString& fmt,
			std::vector<wxFileOffset>* pbegpos = nullptr, std::vector<wxFileOffset>* pendpos = nullptr,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;
		virtual int FindAll(const wxString& expr, bool bFirstOnly,
			std::vector<wxFileOffset>* pbegpos, std::vector<wxFileOffset>* pendpos,
			wxFileOffset rangeFrom = -1, wxFileOffset rangeTo = -1) override;

		virtual void SetOption(bool case_sensitive, bool whole_word) override {}
	};

	/// Plain text search (Sunday / Boyer-Moore-Horspool style jump table). 一般文字搜尋（Sunday／Boyer-Moore-Horspool 式的跳躍表）。
	struct StringSearcher : public TextSearcher
	{
		StringSearcher(MadEdit* edit) : TextSearcher(edit, false) {}
	private:
		virtual MadSearchResult Replace(/*OUT*/ucs4string& out, const MadCaretPos& beginpos, const MadCaretPos& endpos,
			const wxString& expr, const wxString& fmt) override;
		virtual bool SearchingPrepare(const ucs4string& exprstr, const wxString& text) override;
		virtual bool DoSearch(bool& found, UCIterator& fbegin, UCIterator& fend,
			const UCIterator& start, const UCIterator& end, const ucs4string& exprstr) override;
	};

	/// Regular expression search with boost::xpressive on UCS-4 chars. 使用 boost::xpressive 對 UCS-4 字元進行正規表示式搜尋。
	struct RegexSearcher : public TextSearcher
	{
		RegexSearcher(MadEdit* edit) : TextSearcher(edit, true) {}
	private:
		virtual MadSearchResult Replace(/*OUT*/ucs4string& out, const MadCaretPos& beginpos, const MadCaretPos& endpos,
			const wxString& expr, const wxString& fmt) override;
		virtual bool SearchingPrepare(const ucs4string& exprstr, const wxString& text) override;
		virtual bool DoSearch(bool& found, UCIterator& fbegin, UCIterator& fend,
			const UCIterator& start, const UCIterator& end, const ucs4string& exprstr) override;
	};

	/// Owns the three searchers of an editor and picks the right one. 擁有一個編輯器的三種搜尋器，並挑選適用的一種。
	struct AutoSearcher
	{
		WXMSearcher* Searcher(bool inhex, bool use_regex)
		{
			if (inhex)
				return reinterpret_cast<WXMSearcher*>(&m_hex_searcher);

			if (use_regex)
				return reinterpret_cast<WXMSearcher*>(&m_regex_searcher);

			return reinterpret_cast<WXMSearcher*>(&m_str_searcher);
		}

		AutoSearcher(MadEdit* edit) : m_str_searcher(edit), m_regex_searcher(edit), m_hex_searcher(edit) {}
	private:
		StringSearcher m_str_searcher;
		RegexSearcher m_regex_searcher;
		HexSearcher m_hex_searcher;
	};
} //namespace wxm

#endif //_WXM_SEARCHER_H_
