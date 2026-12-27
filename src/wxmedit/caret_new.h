///////////////////////////////////////////////////////////////////////////////
// Name:        wx/generic/caret.h
// Purpose:     generic wxCaret class
// Author:      Vadim Zeitlin (original code by Robert Roebling)
// Modified by: madedit 2005-08-17, changed DoDraw() function
//              JiaYanwei 2018-03-03, synchronized with wxWidgets 3.0
// Created:     25.05.99
// Copyright:   (c) wxWidgets team
// Licence:     wxWindows licence
///////////////////////////////////////////////////////////////////////////////

/**
 * @file caret_new.h
 * @brief A generic blinking caret drawn by the editor itself.
 *        由編輯器自行繪製的通用閃爍插入點（游標）。
 *
 * Based on wxWidgets' generic wxCaret. It saves the pixels under the caret
 * and draws the caret by inverting its rectangle, so it works the same on
 * all platforms. The editor sets its size (a block in overwrite mode, a
 * thin bar in insert mode).
 * 以 wxWidgets 的通用 wxCaret 為基礎。它會保存插入點下方的像素，並以反相
 * 矩形的方式繪製，因此在各平台上表現一致。大小由編輯器設定（覆寫模式為
 * 方塊，插入模式為細線）。
 */
#ifndef _WXMEDIT_CARET_NEW_H_
#define _WXMEDIT_CARET_NEW_H_

#include "../xm/cxx11.h"

#include <wx/timer.h>
#include <wx/caret.h>

class wxCaretNew;

/// Timer that makes the caret blink. 使插入點閃爍的計時器。
class wxCaretTimerNew : public wxTimer
{
public:
    wxCaretTimerNew(wxCaretNew *caret);
    virtual void Notify() override;

private:
    wxCaretNew *m_caret;
};

/// The editor's caret; MadEdit calls DoDraw() while painting. 編輯器的插入點；MadEdit 在繪製時呼叫 DoDraw()。
class wxCaretNew : public wxCaret
{
    friend class MadEdit;       // for DoDraw()
public:
    // ctors
    // -----
        // default - use Create()
    wxCaretNew() : m_timer(this) { InitGeneric(); }
        // creates a block caret associated with the given window
    wxCaretNew(wxWindowBase *window, int width, int height)
        : wxCaret(window, width, height), m_timer(this) { InitGeneric(); }
    wxCaretNew(wxWindowBase *window, const wxSize& size)
        : wxCaret(window, size), m_timer(this) { InitGeneric(); }

    virtual ~wxCaretNew();

    // implementation
    // --------------

    // called by wxWindow (not using the event tables)
    virtual void OnSetFocus() override;
    virtual void OnKillFocus() override;

    // called by wxCaretTimerNew
    void OnTimer();

protected:
    virtual void DoShow() override;
    virtual void DoHide() override;
    virtual void DoMove() override;
    virtual void DoSize() override;

    // blink the caret once
    void Blink();

    // refresh the caret
    void Refresh();

    // draw the caret on the given DC
    void DoDraw(wxDC *dc);

private:
    // GTK specific initialization
    void InitGeneric();

    // the bitmap holding the part of window hidden by the caret when it was
    // at (m_xOld, m_yOld)
    wxBitmap      m_bmpUnderCaret;
    int           m_xOld,
                  m_yOld;

    wxCaretTimerNew  m_timer;
    bool          m_blinkedOut,     // true => caret hidden right now
                  m_hasFocus;       // true => our window has focus
};

#endif // _WXMEDIT_CARET_NEW_H_
