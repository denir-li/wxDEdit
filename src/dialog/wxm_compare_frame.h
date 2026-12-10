///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        dialog/wxm_compare_frame.h
// Description: side-by-side comparison of two documents (like Meld),
//              merging of blocks, patch export / apply / view
// Copyright:   2026  Denir Li  <denir-li@users.noreply.github.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

#ifndef _WXM_COMPARE_FRAME_H_
#define _WXM_COMPARE_FRAME_H_

#include <wx/wx.h>

class MadEdit;

namespace wxm
{

// Tools > Compare Files...: choose two documents (open or on disk) and compare them
void ShowCompareFilesDialog(wxWindow* parent);

// Tools > Apply Patch...: apply a unified diff to the files it names (or to the
// current document); the result is left unsaved in the editor (one Undo step)
void ApplyPatchFile(wxWindow* parent);

// Tools > View Patch...: show the original files and the patched texts side by side
void ViewPatchFile(wxWindow* parent);

// is the editor still open in the main window?
bool IsEditorOpen(MadEdit* edit);

} // namespace wxm

#endif // _WXM_COMPARE_FRAME_H_
