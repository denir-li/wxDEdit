///////////////////////////////////////////////////////////////////////////////
// vim:         ts=4 sw=4
// Name:        dialog/wxm_compare_frame.h
// Description: side-by-side comparison of two documents (like Meld),
//              merging of blocks, patch export / apply / view
// Copyright:   2026  Denir Li  <denir-li@users.noreply.github.com>
// License:     GPLv3
///////////////////////////////////////////////////////////////////////////////

/**
 * @file wxm_compare_frame.h
 * @brief File compare window (two documents side by side, like Meld),
 *        merging of differences, and patch export / apply / view.
 *        檔案比較視窗（兩份文件並排，類似 Meld）、差異區塊的合併，
 *        以及 patch 的匯出、套用與檢視。
 */
#ifndef _WXM_COMPARE_FRAME_H_
#define _WXM_COMPARE_FRAME_H_

#include <wx/wx.h>

class MadEdit;

namespace wxm
{

/**
 * @brief Tools > Compare Files...: choose two documents (open or on disk)
 *        and show them in a compare window.
 *        工具 > 比較檔案…：選擇兩份文件（已開啟或磁碟上的檔案），在比較視窗中顯示。
 */
void ShowCompareFilesDialog(wxWindow* parent);

/**
 * @brief Tools > Apply Patch...: apply a unified diff to the files it names
 *        (or to the current document). The result stays unsaved in the
 *        editor, as one Undo step, so it can be checked first.
 *        工具 > 套用 Patch…：將 unified diff 套用到其中列出的檔案（或目前的文件）。
 *        結果留在編輯器中尚未存檔，且只佔一個復原步驟，方便先行檢查。
 */
void ApplyPatchFile(wxWindow* parent);

/**
 * @brief Tools > View Patch...: show each original file and its patched
 *        text side by side (only the hunks if the original is missing).
 *        工具 > 檢視 Patch…：並排顯示每個原始檔案與套用 patch 後的文字
 *        （找不到原始檔案時只顯示各區段）。
 */
void ViewPatchFile(wxWindow* parent);

/// Is this editor still a page of the main window? 此編輯器是否仍是主視窗中的一個分頁？
bool IsEditorOpen(MadEdit* edit);

} // namespace wxm

#endif // _WXM_COMPARE_FRAME_H_
