///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        wxm/status_bar.h
// Description: Status Bar Functions
// Copyright:   2016-2023  JiaYanwei   <wxmedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

#ifndef _WXM_STATUS_BAR_H_
#define _WXM_STATUS_BAR_H_

#include "../xm/cxx11.h"

#ifdef _MSC_VER
# pragma warning( push )
# pragma warning( disable : 4996 )
#endif
// disable 4996 {
#include <wx/statusbr.h>
// disable 4996 }
#ifdef _MSC_VER
# pragma warning( pop )
#endif

class MadEditFrame;
namespace wxm
{

enum WXMSTB_FIELDS { STBF_HELP = 0, STBF_ROWCOL, STBF_CHARPOS, STBF_SELECTION, STBF_ENCFMT, STBF_READONLY, STBF_INSOVR };
struct WXMStatusBar
{
	void Init(MadEditFrame* frame, wxWindowID id);
	void Resize();
	void Attach();
	void ConnectSizeEvent(wxObjectEventFunction func);

	void Update()
	{
		m_statusbar->Update();
	}

	// the fields 1-6 get wider when their text needs it, so that the help field
	// (search results, menu help) keeps the rest of the width
	void SetField(WXMSTB_FIELDS field, const wxString& s);

	WXMStatusBar() : m_frame(nullptr), m_statusbar(nullptr)
	{
		for (int i = 0; i < 7; ++i) m_need[i] = m_width[i] = 0;
	}
private:
	MadEditFrame* m_frame;
	wxStatusBar* m_statusbar;
	int m_need[7]; // widths needed by the texts shown so far
	int m_width[7]; // current field widths
};

WXMStatusBar& GetFrameStatusBar();

} // namespace wxm

#endif //_WXM_STATUS_BAR_H_
