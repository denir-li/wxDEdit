///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        wxm/status_bar.cpp
// Description: Status Bar Functions
// Copyright:   2016-2023  JiaYanwei   <wxmedit@gmail.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

#include "status_bar.h"
#include "../wxmedit_frame.h"

#ifdef _DEBUG
#include <crtdbg.h>
#define new new(_NORMAL_BLOCK ,__FILE__, __LINE__)
#endif

namespace wxm
{

void WXMStatusBar::Init(MadEditFrame* frame, wxWindowID id)
{
	m_frame = frame;
	m_statusbar = new wxStatusBar(m_frame, id);

#if defined(__WXGTK__) || wxMAJOR_VERSION == 2
	m_statusbar->SetFont(wxFont(9, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL, false));
#endif
}

void WXMStatusBar::Resize()
{
	// minimum width-height ratios for fields; a field gets wider when its text needs it
#ifdef __WXMSW__
	static const float W_H_RATIOS[7] = { 0.0f, 4.0f, 6.0f, 3.0f, 3.0f, 1.5f, 1.5f };
#else
	static const float W_H_RATIOS[7] = { 0.0f, 4.0f, 6.0f, 3.0f, 3.0f, 1.5f, 1.5f };
#endif

	int h = m_statusbar->GetClientSize().GetHeight();

#if defined(__WXMSW__) && wxMAJOR_VERSION > 2
	static const int MARGIN = 5;
#else
	static const int MARGIN = 1;
#endif

	// calculate status bar field widths
	int width_1to6 = MARGIN;
	int widths[7] = { 0, 0, 0, 0, 0, 0, 0 };
	for (int i = 1; i < 7; ++i)
	{
		int w = int(W_H_RATIOS[i] * h);
		if (w < m_need[i])
			w = m_need[i];
		widths[i] = w;
		width_1to6 += w + MARGIN*2;
	}
	width_1to6 += int(0.8f * h);

	int width_0 = m_statusbar->GetClientSize().GetWidth() - width_1to6;
	widths[0] = (width_0 < 0) ? 0 : width_0;

	for (int i = 0; i < 7; ++i)
		m_width[i] = widths[i];
	m_statusbar->SetFieldsCount(7, widths);
}

void WXMStatusBar::SetField(WXMSTB_FIELDS field, const wxString& s)
{
	m_statusbar->SetStatusText(s, (int)field);

	if (field == STBF_HELP || s.IsEmpty())
		return;

	// text width plus the padding of the field (the last one is next to the size grip)
	int h = m_statusbar->GetClientSize().GetHeight();
	int w = m_statusbar->GetTextExtent(s).GetWidth() + int((field == STBF_INSOVR? 1.6f: 0.8f) * h);
	if (w > m_need[field])
	{
		m_need[field] = w;
		if (w > m_width[field])
			Resize();
	}
}

void WXMStatusBar::Attach()
{
	m_frame->SetStatusBar(m_statusbar);
}

void WXMStatusBar::ConnectSizeEvent(wxObjectEventFunction func)
{
	m_statusbar->Connect(wxEVT_SIZE, func);
}

WXMStatusBar& GetFrameStatusBar()
{
	return g_MainFrame->m_wxmstatusbar;
}

} //namespace wxm
