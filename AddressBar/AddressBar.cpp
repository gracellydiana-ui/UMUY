/*
 * AddressBar.cpp: Implements the address bar toolbar.
 */

#include "stdafx.h"
#include "framework.h"
#include "resource.h"
#include "ClassicExplorer_i.h"
#include "dllmain.h"
#include <commoncontrols.h>
#include "util/shell_helpers.h"
#include "util/util.h"

#include "AddressBar.h"
#include "winreg.h"

#include <vector>
#include <algorithm>

std::wstring CAddressBar::m_goText = L"";

/*
 * OnCreate: Handle the WM_CREATE message sent out and create the address bar controls.
 */
LRESULT CAddressBar::OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	HINSTANCE moduleInstance = _AtlBaseModule.GetModuleInstance();

	m_showGoButton = true;

	CEUtil::CESettings cS = CEUtil::GetCESettings();
	m_showGoButton = cS.showGoButton;
	m_theme = cS.theme;

	if (m_goText == L"")
	{
		HMODULE explorerframe = LoadLibrary(L"explorerframe.dll");
		if (explorerframe)
		{
			WCHAR* goText = new WCHAR[32];
			LoadStringW(explorerframe, 12656, goText, 32);
			m_goText = goText;
			delete[] goText;
			FreeLibrary(explorerframe);

			m_goText.erase(m_goText.begin());
			auto it = m_goText.begin();
			while (it != m_goText.end())
			{
				if (*it == L' ')
				{
					m_goText.erase(it, m_goText.end());
					break;
				}
				++it;
			}
		}
		else
			m_goText = L"Go";
	}

	// Window styles from CAddressBand::_CreateAddressBand (browseui address.cpp).
	// The previous CCS_NODIVIDER | CCS_NOMOVEY | CBS_OWNERDRAWFIXED combination
	// aliased to CBS_AUTOHSCROLL | CBS_DROPDOWN | CBS_OWNERDRAWFIXED — and
	// CBS_OWNERDRAWFIXED is not a supported ComboBoxEx style; it breaks the
	// control's own item drawing (blank/garbled dropdown items).
	m_toolbar = CreateWindowEx(
		WS_EX_TOOLWINDOW,
		WC_COMBOBOXEXW,
		nullptr,
		WS_TABSTOP | WS_CHILD | WS_CLIPCHILDREN | WS_VISIBLE | CBS_DROPDOWN | CBS_AUTOHSCROLL,
		0, 0, 500, 250,
		m_hWnd,
		nullptr,
		moduleInstance,
		nullptr
	);

	if (m_toolbar == nullptr)
	{
		return E_FAIL;
	}

	SetWindowSubclass(m_toolbar, ComboboxSubclassProc, (UINT_PTR)this, (DWORD_PTR)this);

	::SendMessageW(
		m_toolbar,
		CBEM_SETEXTENDEDSTYLE,
		CBES_EX_CASESENSITIVE | CBES_EX_NOSIZELIMIT,
		CBES_EX_CASESENSITIVE | CBES_EX_NOSIZELIMIT
	);
	m_comboBox = (HWND)::SendMessageW(m_toolbar, CBEM_GETCOMBOCONTROL, 0, 0);
	m_comboBoxEditCtl = (HWND)::SendMessageW(m_toolbar, CBEM_GETEDITCONTROL, 0, 0);

	SetWindowSubclass(m_comboBox, RealComboboxSubclassProc, (UINT_PTR)this, (DWORD_PTR)this);
	SetWindowSubclass(m_comboBoxEditCtl, RealComboboxSubclassProc, (UINT_PTR)this, (DWORD_PTR)this);

	// Set the address bar combobox to use the shell image list.
	// This is required in order for icons to be able to render in the address bar.
	IImageList *piml;
	SHGetImageList(SHIL_SMALL, IID_IImageList, (void**)&piml);
	if (piml)
	{
		::SendMessageW(
			m_toolbar,
			CBEM_SETIMAGELIST,
			0,
			(LPARAM)piml
		);
	}

	// Provides autocomplete capabilities to the combobox editor.
	// This is a standard shell API, surprisingly enough.
	SHAutoComplete(m_comboBoxEditCtl, SHACF_FILESYSTEM | SHACF_URLALL | SHACF_USETAB);

	if (m_showGoButton)
	{
		CreateGoButton();
	}

	return S_OK;
}

/*
 * CreateGoButton: Creates the control window for the "Go" button.
 * 
 * TODO: Implement the ability to properly toggle this feature.
 */
LRESULT CAddressBar::CreateGoButton()
{
	HINSTANCE moduleInstance = _AtlBaseModule.GetModuleInstance();

	TBBUTTON goButtonInfo[] = { {0, 1, TBSTATE_ENABLED, 0} };
	HINSTANCE resourceInstance = _AtlBaseModule.GetResourceInstance();

	// Glyph sources match CAddressBand::_CreateGoButton (browseui address.cpp):
	// - Win2K: browseui IDB_GO/IDB_GOHOT, 16px cells (2k_go_* are the authentic bitmaps)
	// - XP:    shell32 IDB_TB_GO_DEF_20/HOT_20, 20px cells (SHUseClassicToolbarGlyphs
	//          is FALSE on XP at >8bpp, so XP always uses the 20px strips)
	// Both use the magenta mask; the XP bitmaps contain no magenta and draw opaque.
	int go_inactive_bitmap = IDB_2K_GO_INACTIVE;
	int go_active_bitmap = IDB_2K_GO_ACTIVE;
	int cxGoGlyph = 16;
	if (m_theme == CLASSIC_EXPLORER_XP)
	{
		go_inactive_bitmap = IDB_XP_GO_INACTIVE;
		go_active_bitmap = IDB_XP_GO_ACTIVE;
		cxGoGlyph = 20;
	}
	COLORREF crGoMask = RGB(255, 0, 255);

	m_himlGoInactive = ImageList_LoadImageW(
		resourceInstance,
		MAKEINTRESOURCEW(go_inactive_bitmap),
		cxGoGlyph,
		0,
		crGoMask,
		IMAGE_BITMAP,
		LR_CREATEDIBSECTION
	);

	m_himlGoActive = ImageList_LoadImageW(
		resourceInstance,
		MAKEINTRESOURCEW(go_active_bitmap),
		cxGoGlyph,
		0,
		crGoMask,
		IMAGE_BITMAP,
		LR_CREATEDIBSECTION
	);


	m_goButton = CreateWindowEx(
		WS_EX_TOOLWINDOW,
		TOOLBARCLASSNAMEW,
		nullptr,
		WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | TBSTYLE_LIST | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS |
		CCS_NODIVIDER | CCS_NOPARENTALIGN | CCS_NORESIZE,
		0,
		0,
		50,
		50,
		m_toolbar,
		nullptr,
		moduleInstance,
		nullptr
	);

	if (!m_goButton)
	{
		return E_FAIL;
	}

	::SendMessage(m_goButton, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0); // 1 button
	::SendMessage(m_goButton, TB_SETMAXTEXTROWS, 1, 0);
	::SendMessage(m_goButton, TB_SETBUTTONWIDTH, 0, MAKELONG(0, 500)); // browseui address.cpp

	if (m_himlGoInactive)
		::SendMessage(m_goButton, TB_SETIMAGELIST, 0, (LPARAM)m_himlGoInactive);

	if (m_himlGoActive)
		::SendMessage(m_goButton, TB_SETHOTIMAGELIST, 0, (LPARAM)m_himlGoActive);

	// 2K only: comctl32 v5 drew the list-mode icon SM_CXEDGE further right than
	// modern comctl32 does. Register padded copies as image list #1 and point the
	// button at them — layout metrics still come from the 16px list #0, so only the
	// drawn glyph moves. (Real XP ran on comctl32 v6, so the XP skin is already
	// correct without this.)
	BOOL fPadGoGlyph = FALSE;
	if (m_theme == CLASSIC_EXPLORER_2K)
	{
		int pad = GetSystemMetrics(SM_CXEDGE);
		m_himlGoInactivePadded = CEUtil::CreatePaddedImageListCopy(m_himlGoInactive, pad);
		m_himlGoActivePadded   = CEUtil::CreatePaddedImageListCopy(m_himlGoActive, pad);
		if (m_himlGoInactivePadded && m_himlGoActivePadded)
		{
			::SendMessage(m_goButton, TB_SETIMAGELIST, 1, (LPARAM)m_himlGoInactivePadded);
			::SendMessage(m_goButton, TB_SETHOTIMAGELIST, 1, (LPARAM)m_himlGoActivePadded);
			fPadGoGlyph = TRUE;
		}
	}

	WCHAR pwszGoLabel[255];

	::SendMessage(m_goButton, TB_ADDSTRINGW, 0, (LPARAM)m_goText.c_str());

	// add the go button:
	if (fPadGoGlyph)
		goButtonInfo[0].iBitmap = MAKELONG(0, 1);   // glyph 0 from padded list #1
	::SendMessage(m_goButton, TB_ADDBUTTONSW, 1, (LPARAM)&goButtonInfo);
	::SendMessage(m_goButton, TB_AUTOSIZE, 0, 0);
	::ShowWindow(m_goButton, TRUE);

	return S_OK;
}

/*
 * InitComboBox: Initialise the address bar combobox.
 * 
 * This is only called once every time a new explorer window is opened.
 */
HRESULT CAddressBar::InitComboBox()
{
	RefreshCurrentAddress();

	return S_OK;
}

/*
 * OnDestroy: Handle WM_DESTROY messages.
 */
LRESULT CAddressBar::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	PurgeDropdown();
	if (m_pidlPendingNav)
	{
		ILFree(m_pidlPendingNav);
		m_pidlPendingNav = nullptr;
	}
	return 0;
}

// ================================================================================================
// Dropdown list population — port of browseui's CSNSList ("Shell Name Space List /
// DriveList", snslist.cpp). The dropdown shows the ancestor chain from Desktop to
// the current folder, then Desktop's children at indent 1 and My Computer's children
// at indent 2, skipping items already present in the chain.
//

PIDLIST_ABSOLUTE CAddressBar::GetDropdownItemPidl(int iItem)
{
	COMBOBOXEXITEMW cei = {};
	cei.mask = CBEIF_LPARAM;
	cei.iItem = iItem;
	if (!::SendMessageW(m_toolbar, CBEM_GETITEMW, 0, (LPARAM)&cei))
		return nullptr;
	return (PIDLIST_ABSOLUTE)cei.lParam;
}

int CAddressBar::GetDropdownItemIndent(int iItem)
{
	COMBOBOXEXITEMW cei = {};
	cei.mask = CBEIF_INDENT;
	cei.iItem = iItem;
	if (!::SendMessageW(m_toolbar, CBEM_GETITEMW, 0, (LPARAM)&cei))
		return -1;
	return cei.iIndent;
}

void CAddressBar::PurgeDropdown()
{
	if (!m_toolbar)
		return;

	int nCount = (int)::SendMessageW(m_toolbar, CB_GETCOUNT, 0, 0);
	for (int i = nCount - 1; i >= 0; i--)
	{
		// Free the stored pidl ourselves — CBEN_DELETEITEM only carries the
		// item index at this point, not the lParam.
		PIDLIST_ABSOLUTE pidl = GetDropdownItemPidl(i);
		if (pidl)
			ILFree(pidl);
		::SendMessageW(m_toolbar, CBEM_DELETEITEM, i, 0);
	}
}

// CSNSList::_AddItem — resolved eagerly instead of via CBEN_GETDISPINFO callbacks
void CAddressBar::AddDropdownItem(PCIDLIST_ABSOLUTE pidl, int iInsert, int iIndent)
{
	WCHAR szName[MAX_PATH] = {};
	PWSTR pszName = nullptr;
	if (SUCCEEDED(SHGetNameFromIDList(pidl, SIGDN_PARENTRELATIVEFORADDRESSBAR, &pszName)) && pszName)
	{
		wcsncpy_s(szName, pszName, _TRUNCATE);
		CoTaskMemFree(pszName);
	}

	SHFILEINFOW sfi = {};
	SHFILEINFOW sfiOpen = {};
	SHGetFileInfoW((LPCWSTR)pidl, 0, &sfi, sizeof(sfi),
		SHGFI_PIDL | SHGFI_SYSICONINDEX | SHGFI_SMALLICON);
	SHGetFileInfoW((LPCWSTR)pidl, 0, &sfiOpen, sizeof(sfiOpen),
		SHGFI_PIDL | SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_OPENICON);

	COMBOBOXEXITEMW cei = {};
	cei.mask = CBEIF_TEXT | CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_INDENT | CBEIF_LPARAM;
	cei.iItem = iInsert;
	cei.pszText = szName;
	cei.iImage = sfi.iIcon;
	cei.iSelectedImage = sfiOpen.iIcon;
	cei.iIndent = iIndent;
	cei.lParam = (LPARAM)ILCloneFull(pidl);
	::SendMessageW(m_toolbar, CBEM_INSERTITEMW, 0, (LPARAM)&cei);
}

// CSNSList::_FillOneLevel — insert the sorted folder children of combo item iItem
// right after it at the given indent, skipping the child already present from the
// ancestor chain (and its iDepth - iIndent descendants).
void CAddressBar::FillOneLevel(int iItem, int iIndent, int iDepth)
{
	PIDLIST_ABSOLUTE pidl = GetDropdownItemPidl(iItem);
	if (!pidl)
		return;

	CComPtr<IShellFolder> psfDesktop;
	if (FAILED(SHGetDesktopFolder(&psfDesktop)))
		return;

	CComPtr<IShellFolder> psf;
	if (ILIsEmpty(pidl))
		psf = psfDesktop;
	else if (FAILED(psfDesktop->BindToObject(pidl, nullptr, IID_IShellFolder, (void**)&psf)))
		return;

	// GetSortedIDList (browseui util.cpp): folders only, hidden per shell state
	SHELLSTATE ss = {};
	SHGetSetSettings(&ss, SSF_SHOWALLOBJECTS, FALSE);

	std::vector<PITEMID_CHILD> children;
	CComPtr<IEnumIDList> penum;
	if (SUCCEEDED(psf->EnumObjects(nullptr,
			ss.fShowAllObjects ? (SHCONTF_FOLDERS | SHCONTF_INCLUDEHIDDEN) : SHCONTF_FOLDERS,
			&penum)) && penum)
	{
		PITEMID_CHILD pidlChild = nullptr;
		ULONG celt = 0;
		while (penum->Next(1, &pidlChild, &celt) == S_OK && celt == 1)
			children.push_back(pidlChild);
	}

	IShellFolder* psfRaw = psf;
	std::sort(children.begin(), children.end(),
		[psfRaw](PCUITEMID_CHILD a, PCUITEMID_CHILD b)
		{
			HRESULT hr = psfRaw->CompareIDs(0, a, b);
			return SUCCEEDED(hr) && (short)HRESULT_CODE(hr) < 0;
		});

	int iInsert = iItem + 1;

	// The next item, if at this indent, is the ancestor-chain child we must not duplicate
	PIDLIST_ABSOLUTE pidlAlreadyThere = GetDropdownItemPidl(iInsert);
	if (pidlAlreadyThere && GetDropdownItemIndent(iInsert) != iIndent)
		pidlAlreadyThere = nullptr;

	for (size_t i = 0; i < children.size(); i++, iInsert++)
	{
		PIDLIST_ABSOLUTE pidlFull = ILCombine(pidl, children[i]);
		if (pidlFull)
		{
			if (pidlAlreadyThere && ILIsEqual(pidlFull, pidlAlreadyThere))
			{
				// Already added as part of the chain — skip it and its descendants
				iInsert += iDepth - iIndent;
			}
			else
			{
				AddDropdownItem(pidlFull, iInsert, iIndent);
			}
			ILFree(pidlFull);
		}
	}

	for (PITEMID_CHILD p : children)
		ILFree(p);
}

// CSNSList::_Populate
HRESULT CAddressBar::PopulateDropdown()
{
	if (!m_toolbar)
		return E_FAIL;

	PurgeDropdown();

	PIDLIST_ABSOLUTE pidl = nullptr;
	if (FAILED(GetCurrentFolderPidl(&pidl)) || !pidl)
		return E_FAIL;

	// Depth = number of SHITEMIDs in the current pidl
	int iDepth = 0;
	for (PCUIDLIST_RELATIVE p = pidl; !ILIsEmpty(p); p = ILGetNext(p))
		iDepth++;

	// Insert the ancestor chain: current folder down to Desktop, each at index 0
	PIDLIST_ABSOLUTE pidlTemp = ILCloneFull(pidl);
	if (pidlTemp)
	{
		int iIndent = iDepth;
		do
		{
			AddDropdownItem(pidlTemp, 0, iIndent);
			ILRemoveLastID(pidlTemp);
			iIndent--;
		} while (iIndent >= 0);
		ILFree(pidlTemp);
	}

	// Expand the Desktop level
	FillOneLevel(0, 1, iDepth);

	// Expand My Computer ("the drives dropdown")
	PIDLIST_ABSOLUTE pidlMyComputer = nullptr;
	if (SUCCEEDED(SHGetSpecialFolderLocation(nullptr, CSIDL_DRIVES, &pidlMyComputer)) && pidlMyComputer)
	{
		int nCount = (int)::SendMessageW(m_toolbar, CB_GETCOUNT, 0, 0);
		for (int i = 0; i < nCount; i++)
		{
			PIDLIST_ABSOLUTE pidlItem = GetDropdownItemPidl(i);
			if (pidlItem && ILIsEqual(pidlItem, pidlMyComputer))
			{
				FillOneLevel(i, 2, iDepth);
				break;
			}
		}
		ILFree(pidlMyComputer);
	}

	ILFree(pidl);
	return S_OK;
}

/*
 * DrawComboItem: Draw one combobox item.
 *
 * Port of comctl32 v5 ComboEx_OnDrawItem (win2k comboex.c). Modern comctl32
 * paints a full-row selection bar; v5 paints an opaque highlight around the
 * text only, a dotted focus rect, and blends the icon with the highlight
 * color (ILD_SELECTED | ILD_FOCUS) — the classic Win2K dropdown look.
 */
void CAddressBar::DrawComboItem(LPDRAWITEMSTRUCT pdis)
{
	constexpr int COMBOEX_MARGIN = 4;    // COMBO_MARGIN
	constexpr int COMBOEX_BORDER = 3;    // COMBO_BORDER
	constexpr int COMBOEX_INDENT = 10;   // pce->cxIndent

	HDC hdc = pdis->hDC;
	RECT rc = pdis->rcItem;
	WCHAR szText[MAX_PATH] = {};
	int offset = 0;
	int cxIcon = 0, cyIcon = 0;
	BOOL fSelected = FALSE;
	BOOL fNoText = FALSE;

	rc.top += GetSystemMetrics(SM_CYBORDER);

	COMBOBOXEXITEMW cei = {};
	cei.mask = CBEIF_TEXT | CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_INDENT | CBEIF_OVERLAY;
	cei.pszText = szText;
	cei.cchTextMax = ARRAYSIZE(szText);
	cei.iItem = (pdis->itemID == (UINT)-1) ? -1 : (int)pdis->itemID;
	::SendMessageW(m_toolbar, CBEM_GETITEMW, 0, (LPARAM)&cei);

	if (pdis->itemID != (UINT)-1 &&
		(int)pdis->itemID == (int)::SendMessageW(m_comboBox, CB_GETCURSEL, 0, 0))
	{
		fSelected = TRUE;
	}

	HIMAGELIST himl = (HIMAGELIST)::SendMessageW(m_toolbar, CBEM_GETIMAGELIST, 0, 0);
	if (himl)
	{
		ImageList_GetIconSize(himl, &cxIcon, &cyIcon);
		if (cxIcon)
			cxIcon += COMBOEX_MARGIN;
	}

	// if we're not drawing the edit box, figure out how far to indent over
	if (!(pdis->itemState & ODS_COMBOBOXEDIT))
		offset = (COMBOEX_INDENT * cei.iIndent) + COMBOEX_BORDER;
	else if (m_comboBoxEditCtl)
		fNoText = TRUE;   // the edit control draws the text itself

	int xCombo = rc.left + offset;
	int xString = xCombo + cxIcon;
	rc.left = xString;

	int iLen = lstrlenW(szText);
	SIZE sizeText = {};
	GetTextExtentPoint32W(hdc, szText, iLen, &sizeText);

	rc.right = rc.left + sizeText.cx;
	rc.left--;
	rc.right++;

	if (pdis->itemAction != ODA_FOCUS)
	{
		int yMid = (rc.top + rc.bottom) / 2;
		int yString = yMid - (sizeText.cy / 2);

		BOOL fTextHighlight = FALSE;
		if (pdis->itemState & ODS_SELECTED)
		{
			// v5 skips the highlight for the edit item of an editable combo
			if (!(pdis->itemState & ODS_COMBOBOXEDIT) || !m_comboBoxEditCtl)
				fTextHighlight = TRUE;
		}

		SetBkColor(hdc, GetSysColor(fTextHighlight ? COLOR_HIGHLIGHT : COLOR_WINDOW));
		SetTextColor(hdc, GetSysColor(fTextHighlight ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));

		if ((pdis->itemState & ODS_COMBOBOXEDIT) && (rc.right > pdis->rcItem.right))
		{
			// Need to clip as user does not!
			rc.right = pdis->rcItem.right;
		}

		if (!fNoText)
			ExtTextOutW(hdc, xString, yString, ETO_OPAQUE | ETO_CLIPPED, &rc, szText, iLen, nullptr);

		if (himl && (pdis->itemID != (UINT)-1 || cei.iImage >= 0))
		{
			// Selected items draw the icon blended with the highlight color —
			// the subtle tint real Win2K shows on the selected item's icon
			ImageList_Draw(himl,
				fSelected ? cei.iSelectedImage : cei.iImage,
				hdc, xCombo, yMid - (cyIcon / 2),
				INDEXTOOVERLAYMASK(cei.iOverlay) |
				((pdis->itemState & ODS_SELECTED) ? (ILD_SELECTED | ILD_FOCUS) : ILD_NORMAL));
		}
	}

	if ((pdis->itemAction == ODA_FOCUS || (pdis->itemState & ODS_FOCUS)) && !fNoText)
	{
		// v5 KEYBOARDCUES: the focus rect is suppressed while the control's UI
		// state has UISF_HIDEFOCUS (i.e. until the user navigates by keyboard)
		if (!(::SendMessageW(m_toolbar, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
			DrawFocusRect(hdc, &rc);
	}
}

/*
 * OnCommand: Handle combobox notifications forwarded by the ComboBoxEx.
 */
LRESULT CAddressBar::OnCommand(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	switch (HIWORD(wParam))
	{
	case CBN_DROPDOWN:
		// Populate lazily on drop and cache until navigation invalidates,
		// like CAddressList::_OnCommand / _fFullListValid (addrlist.cpp).
		// Repopulating while the list is dropping glitches the selection
		// highlight, so only do it when actually stale.
		if (!m_fDropdownValid)
		{
			HCURSOR hCursorOld = SetCursor(LoadCursor(nullptr, IDC_WAIT));
			if (SUCCEEDED(PopulateDropdown()))
				m_fDropdownValid = true;
			SetCursor(hCursorOld);
		}
		break;

	case CBN_SELENDOK:
	{
		int iSel = (int)::SendMessageW(m_toolbar, CB_GETCURSEL, 0, 0);
		if (iSel >= 0)
		{
			PIDLIST_ABSOLUTE pidl = GetDropdownItemPidl(iSel);
			if (pidl)
			{
				if (m_pidlPendingNav)
					ILFree(m_pidlPendingNav);
				m_pidlPendingNav = ILCloneFull(pidl);
				// Navigate outside the combobox's selection processing
				PostMessage(WM_NAVIGATE_PENDING, 0, 0);
			}
		}
		break;
	}
	}

	bHandled = FALSE;
	return 0;
}

LRESULT CAddressBar::OnNavigatePending(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	if (m_pidlPendingNav)
	{
		if (m_pShellBrowser)
			m_pShellBrowser->BrowseObject(m_pidlPendingNav, SBSP_SAMEBROWSER | SBSP_ABSOLUTE);
		ILFree(m_pidlPendingNav);
		m_pidlPendingNav = nullptr;
	}
	return 0;
}

/*
 * OnComponentNotifyClick: Handle click events sent out to other components:
 *                         notably, the go button.
 */
LRESULT CAddressBar::OnComponentNotifyClick(WPARAM wParam, LPNMHDR notifyHeader, BOOL &bHandled)
{
	if (notifyHeader->hwndFrom == m_goButton)
	{
		this->Execute();
	}

	return 0;
}

/*
 * OnNotify: Handle WM_NOTIFY messages.
 * 
 * This is used in order to respond to events sent out from the combobox for UX
 * reasons, such as switching the display text with the full path when clicked.
 */
LRESULT CAddressBar::OnNotify(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	LPNMHDR hdr = (LPNMHDR)lParam;

	if (hdr->code == CBEN_ENDEDITW)
	{
		NMCBEENDEDITW *endEdit = (NMCBEENDEDITW *)lParam;
		if (endEdit->iWhy == CBENF_RETURN)
		{
			this->Execute();
		}
		else if (endEdit->iWhy = CBENF_ESCAPE)
		{
			RefreshCurrentAddress();
		}
	}
	else if (hdr->code == CBEN_BEGINEDIT)
	{
		//PNMCBEENDEDITW *beginEdit = (PNMCBEENDEDITW *)lParam;

		if (m_locationHasPhysicalPath)
		{
			::SetWindowTextW(m_comboBoxEditCtl, m_currentPath);
			::SendMessageW(m_comboBoxEditCtl, EM_SETSEL, 0, -1);
		}
	}

	return S_OK;
}

/*
 * ComboboxSubclassProc: Overrides the handling of messages sent to the combobox.
 * 
 * This is used for properly sizing and positioning the address bar controls,
 * among other things.
 */
LRESULT CALLBACK CAddressBar::ComboboxSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
	CAddressBar *self = (CAddressBar *)dwRefData;

	if (uMsg == WM_SIZE || uMsg == WM_WINDOWPOSCHANGING)
	{
		RECT rcGoButton;
		RECT rcComboBox;
		RECT rcRefresh;

		long newHeight;
		long newWidth;

		if (uMsg == WM_SIZE)
		{
			newHeight = HIWORD(lParam);
			newWidth = LOWORD(lParam);
		}
		else if (uMsg == WM_WINDOWPOSCHANGING)
		{
			WINDOWPOS pos = *(WINDOWPOS *)lParam;
			newHeight = pos.cy;
			newWidth = pos.cx;
		}

		// Declare margins:
		constexpr int addressRightMargin = 2;
		int goRightMargin = 0; // Assuming go button is not displayed.
		// Measured against a real XP capture: the go button + combo right edge
		// sit 2px further from the window edge on XP than the rebar band gives
		// us on modern Windows, so the go margin is 4 rather than 2.

		long goButtonWidth = 0;
		long goButtonHeight = 0;
		if (self->m_showGoButton)
		{
			::SendMessageW(self->m_goButton, TB_GETITEMRECT, 0, (LPARAM)&rcGoButton);
			goButtonWidth = rcGoButton.right - rcGoButton.left;
			goButtonHeight = rcGoButton.bottom - rcGoButton.top;

			// Set the right margin of the go button to also display.
			goRightMargin = 4;
		}

		if (uMsg == WM_SIZE)
		{
			DefSubclassProc(hWnd, WM_SIZE, wParam,
				MAKELONG(newWidth - addressRightMargin - goButtonWidth - goRightMargin, newHeight));
		}
		else if (uMsg == WM_WINDOWPOSCHANGING)
		{
			WINDOWPOS pos = *(WINDOWPOS *)lParam;
			pos.cx = newWidth - addressRightMargin - goButtonWidth - goRightMargin;

			DefSubclassProc(hWnd, WM_WINDOWPOSCHANGING, wParam, (LPARAM)&pos);
		}

		if (self->m_showGoButton)
		{
			::GetWindowRect(self->m_comboBox, &rcComboBox);
			::SetWindowPos(
				self->m_goButton,
				nullptr,
				newWidth - goButtonWidth - goRightMargin,
				(rcComboBox.bottom - rcComboBox.top - goButtonHeight) / 2,
				goButtonWidth,
				goButtonHeight,
				SWP_NOOWNERZORDER | SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOZORDER
			);
		}

		return 0;
	}
	else if (uMsg == WM_DRAWITEM)
	{
		// The internal combobox is owner-drawn by the ComboBoxEx; take over its
		// item painting so items render like comctl32 v5 (text-only highlight)
		// instead of the modern full-row selection bar.
		LPDRAWITEMSTRUCT pdis = (LPDRAWITEMSTRUCT)lParam;
		if (pdis->CtlType == ODT_COMBOBOX && pdis->hwndItem == self->m_comboBox)
		{
			self->DrawComboItem(pdis);
			return TRUE;
		}
	}
	else if (uMsg == WM_ERASEBKGND)
	{
		POINT pt = { 0, 0 }, ptOrig;
		HWND parentWindow = self->GetParent();
		::MapWindowPoints(hWnd, parentWindow, &pt, 1);
		OffsetWindowOrgEx((HDC)wParam, pt.x, pt.y, &ptOrig);

		LRESULT result = SendMessage(parentWindow, WM_ERASEBKGND, wParam, 0);
		SetWindowOrgEx((HDC)wParam, ptOrig.x, ptOrig.y, nullptr);

		return result;
	}

	else if (uMsg == WM_NOTIFY)
	{
		// Fix Go button text color on Basic/High Contrast themes
		LPNMHDR hdr = (LPNMHDR)lParam;
		if (hdr->hwndFrom == self->m_goButton && hdr->code == NM_CUSTOMDRAW)
		{
			LPNMTBCUSTOMDRAW pCD = (LPNMTBCUSTOMDRAW)lParam;
			switch (pCD->nmcd.dwDrawStage)
			{
			case CDDS_PREPAINT:
				return CDRF_NOTIFYITEMDRAW;
			case CDDS_ITEMPREPAINT:
				pCD->clrText = GetSysColor(COLOR_BTNTEXT);
				return CDRF_DODEFAULT;
			}
		}
	}

	return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

/*
 * RealComboboxSubclassProc: subclasses the inner combobox and its edit control.
 */
LRESULT CALLBACK CAddressBar::RealComboboxSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
	CAddressBar *self = (CAddressBar *)dwRefData;

	if (uMsg == WM_WINDOWPOSCHANGING && hWnd == self->m_comboBoxEditCtl)
	{
		// comctl32 v5 ComboEx_SizeEditBox places the edit control one *border*
		// (1px) plus the icon from the combo client left; modern comctl32 puts
		// it 1px further right. Nudge it back so the text position matches
		// Win2K/XP screenshots. The comboex recomputes this layout absolutely
		// on every size, so the adjustment does not accumulate.
		WINDOWPOS* pos = (WINDOWPOS*)lParam;
		if (!(pos->flags & SWP_NOMOVE) && pos->x > 0)
		{
			pos->x -= 1;
			if (!(pos->flags & SWP_NOSIZE))
				pos->cx += 1;
		}
	}

	return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

/*
 * SetBrowsers: Set the browser interfaces to use for navigation purposes.
 */
void CAddressBar::SetBrowsers(CComPtr<IShellBrowser> pShellBrowser, CComPtr<IWebBrowser2> pWebBrowser)
{
	m_pShellBrowser = pShellBrowser;
	m_pWebBrowser = pWebBrowser;
}

/*
 * HandleNavigate: Handle a browser navigation event.
 */
HRESULT CAddressBar::HandleNavigate()
{
	// The current folder changed — the cached dropdown contents are stale
	// (CSNSList::_PopulateOneItem sets _fFullListValid = FALSE on navigation)
	m_fDropdownValid = false;

	RefreshCurrentAddress();

	return S_OK;
}

/*
 * RefreshCurrentAddress: Get the respective display name or address of the
 *                        current explorer page and configure the address
 *                        bar respectively.
 * 
 * TODO: Split this up into smaller utility functions for code reuse purposes.
 */
HRESULT CAddressBar::RefreshCurrentAddress()
{
	HRESULT hr = S_OK;
	PIDLIST_ABSOLUTE pidlCurrentFolder;
	CComPtr<IKnownFolderManager> pKnownFolderManager;
	CComPtr<IKnownFolder> pKnownFolder;

	hr = GetCurrentFolderPidl(&pidlCurrentFolder);

	if (hr != S_OK)
		return hr;

	// Get the display text (current path or folder display name)
	ZeroMemory(m_displayName, ARRAYSIZE(m_displayName));
	ZeroMemory(m_currentPath, ARRAYSIZE(m_currentPath));

	hr = pKnownFolderManager.CoCreateInstance(CLSID_KnownFolderManager);

	if (hr != S_OK)
		return hr;

	HRESULT isKnownFolder = pKnownFolderManager->FindFolderFromIDList(
		pidlCurrentFolder,
		&pKnownFolder
	);

	m_locationHasPhysicalPath = SHGetPathFromIDListW(pidlCurrentFolder, m_currentPath);

	// If the check if it's a known folder failed, then the path must be physical:
	if (FAILED(isKnownFolder))
	{
		if (CEUtil::GetCESettings().showFullAddress)
		{
			BOOL hasPath = SUCCEEDED(
				ShellHelpers::GetLocalizedDisplayPath(
					m_currentPath,
					m_displayName,
					ARRAYSIZE(m_displayName)
				)
			);

			// In the case this fails, just put the display name of the folder in its place.
			if (!m_locationHasPhysicalPath)
			{
				hr = GetCurrentFolderName(m_displayName, ARRAYSIZE(m_displayName));

				if (hr != S_OK)
					return hr;
			}
		}
		else
		{
			hr = GetCurrentFolderName(m_displayName, ARRAYSIZE(m_displayName));

			if (hr != S_OK)
				return hr;
		}
	}
	else
	{
		// Known folders can also return a display name that is just a path. In order for
		// localized display paths to work, this needs to be accounted for.
		WCHAR buf[1024];
		hr = GetCurrentFolderName(buf, ARRAYSIZE(buf));

		if (hr != S_OK)
			return hr;

		BOOL shouldCopy = TRUE;

		if (ShellHelpers::IsStringPath(buf) && m_locationHasPhysicalPath)
		{
			// If this fails, then it will just copy the original.
			shouldCopy = !SUCCEEDED(
				ShellHelpers::GetLocalizedDisplayPath(
					m_currentPath,
					m_displayName,
					ARRAYSIZE(m_displayName)
				)
			);
		}

		if (shouldCopy)
		{
			wcscpy_s(m_displayName, buf);
		}
	}

	// Get the folder icon
	CComPtr<IShellFolder> pShellFolder;
	PCITEMID_CHILD pidlChild;

	hr = SHBindToParent(
		pidlCurrentFolder,
		IID_IShellFolder,
		(void **)&pShellFolder,
		&pidlChild
	);

	// Create the combobox item
	COMBOBOXEXITEMW item = { CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_TEXT };
	item.iItem = -1; // -1 = selected item
	item.iImage = SHMapPIDLToSystemImageListIndex(
		pShellFolder,
		pidlChild,
		&item.iSelectedImage
	);
	item.pszText = m_displayName;

	::SendMessageW(
		m_toolbar,
		CBEM_SETITEMW,
		0,
		(LPARAM)&item
	);

	pShellFolder.Release();
	pKnownFolder.Release();
	pKnownFolderManager.Release();

	return S_OK;
}

/*
 * GetCurrentAddressText: Get the current text in the address bar.
 */
BOOL CAddressBar::GetCurrentAddressText(CComHeapPtr<WCHAR> &pszText)
{
	pszText.Free();

	INT cchMax = ::GetWindowTextLengthW(m_comboBoxEditCtl) + sizeof(UNICODE_NULL);
	if (!pszText.Allocate(cchMax))
		return FALSE;

	return ::GetWindowTextW(m_comboBoxEditCtl, pszText, cchMax);
}

HRESULT STDMETHODCALLTYPE CAddressBar::ShowFileNotFoundError(HRESULT hRet)
{
	CComHeapPtr<WCHAR> input;
	if (!GetCurrentAddressText(input))
		return E_FAIL;


	WCHAR szFormat[512];
	WCHAR szMessage[1024];
	WCHAR szTitle[512];
	HINSTANCE hInst = _AtlBaseModule.GetModuleInstance();
	if (m_theme == CLASSIC_EXPLORER_2K)
	{
		LoadStringW(hInst, IDS_NOTFOUND_TEXT_2K, szFormat, 512);
		LoadStringW(hInst, IDS_NOTFOUND_TITLE_2K, szTitle, 512);
	}
	else
	{
		LoadStringW(hInst, IDS_NOTFOUND_TEXT_XP, szFormat, 512);
		LoadStringW(hInst, IDS_NOTFOUND_TITLE_XP, szTitle, 512);

		// The XP error is from IE, and shows a file:// URI.
		// Swap out \ for /.
		int len = wcslen(input);
		for (int i = 0; i < len; i++)
		{
			if (input[i] == L'\\')
				input[i] = L'/';
		}
	}

	swprintf_s(szMessage, szFormat, input);
	::MessageBoxW(m_comboBoxEditCtl, szMessage, szTitle, MB_OK | MB_ICONERROR);

	return hRet;
}

/*
 * Execute: Perform the browse action with the requested address.
 */
HRESULT CAddressBar::Execute()
{
	HRESULT hr = E_FAIL;
	PIDLIST_RELATIVE parsedPidl = nullptr;
	
	// have to be initialised before goto cleanup...
	CComPtr<IShellFolder> pShellFolder;
	CComPtr<IShellFolder> pShellFolder2;

	hr = ParseAddress(&parsedPidl);

	if (hr == HRESULT_FROM_WIN32(ERROR_INVALID_DRIVE) || hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))
	{
		ILFree(parsedPidl);

		if (SUCCEEDED(ExecuteCommandLine()))
			return S_OK;

		return ShowFileNotFoundError(hr);
	}

	if (!parsedPidl)
	{
		return E_FAIL;
	}

	PIDLIST_ABSOLUTE pidlCurrentFolder;
	hr = GetCurrentFolderPidl(&pidlCurrentFolder);
	if (FAILED(hr))
		goto cleanup;

	
	hr = SHGetDesktopFolder(&pShellFolder);
	if (FAILED(hr))
		goto cleanup;

	hr = pShellFolder->CompareIDs(0, pidlCurrentFolder, parsedPidl);

	SHFree(pidlCurrentFolder);
	if (hr == 0)
		goto cleanup;

	hr = m_pShellBrowser->BrowseObject(parsedPidl, 0);
	if (SUCCEEDED(hr))
		goto cleanup;

	HWND topLevelWindow;
	hr = IUnknown_GetWindow(m_pShellBrowser, &topLevelWindow);
	if (FAILED(hr))
		goto cleanup;

	PCUITEMID_CHILD pidlChild;
	hr = SHBindToParent(
		(PCIDLIST_ABSOLUTE)parsedPidl,
		IID_IShellFolder,
		(void **)&pShellFolder2,
		&pidlChild
	);
	if (FAILED(hr))
		goto cleanup;

	// TODO: steal SHInvokeDefaultCommand stuff from WinAPI and ReactOS...

	cleanup:
		ILFree(parsedPidl);

	return hr;
}

/*
 * ParseAddress: Parse the browser address into m_lastParsedPidl.
 */
HRESULT CAddressBar::ParseAddress(PIDLIST_RELATIVE *pidlOut)
{
	HRESULT hr = E_FAIL;

	ULONG eaten = 0, attributes = 0;
	HWND topLevelWindow = nullptr;
	PIDLIST_RELATIVE relativePidl = nullptr;

	// Must be initialised before any gotos...
	CComPtr<IShellFolder> pCurrentFolder = nullptr;
	PIDLIST_ABSOLUTE currentPidl = nullptr;

	// TODO: what is IBrowserService, how to replicate with newer code?
	// I think it is only used for the current PIDL.

	hr = IUnknown_GetWindow(m_pShellBrowser, &topLevelWindow);
	if (FAILED(hr))
		return hr;

	CComHeapPtr<WCHAR> input, address;
	if (!GetCurrentAddressText(input))
		return E_FAIL;

	int addressLength = (wcschr(input, L'%')) ? ::ExpandEnvironmentStringsW(input, nullptr, 0) : 0;
	if (
		addressLength <= 0 ||
		!address.Allocate(addressLength + 1) ||
		!::ExpandEnvironmentStringsW(input, address, addressLength)
	)
	{
		address.Free();
		address.Attach(input.Detach());
	}

	CComPtr<IShellFolder> psfDesktop;
	hr = SHGetDesktopFolder(&psfDesktop);
	if (FAILED(hr))
		goto cleanup;

	// hr = pBrowserService->GetPidl(&currentPidl); // REPLICATE WITHOUT IBrowserService.
	hr = GetCurrentFolderPidl(&currentPidl);
	if (FAILED(hr))
		goto parse_absolute;

	hr = psfDesktop->BindToObject(
		currentPidl,
		nullptr,
		IID_IShellFolder,
		(void **)&pCurrentFolder
	);
	if (FAILED(hr))
		goto parse_absolute;

	hr = pCurrentFolder->ParseDisplayName(
		topLevelWindow,
		nullptr,
		address,
		&eaten,
		&relativePidl,
		&attributes
	);
	if (SUCCEEDED(hr))
	{
		*pidlOut = ILCombine(currentPidl, relativePidl);
		ILFree(relativePidl);
		goto cleanup;
	}

	parse_absolute:
		// Used in case a relative path could not be parsed:
		hr = psfDesktop->ParseDisplayName(
			topLevelWindow,
			nullptr,
			address,
			&eaten,
			pidlOut,
			&attributes
		);

	cleanup:
		if (currentPidl)
			ILFree(currentPidl);

	return hr;
}

/*
 * ExecuteCommandLine: Run the text in the address bar as if it is a shell
 *                     command.
 */
HRESULT CAddressBar::ExecuteCommandLine()
{
	HRESULT hr = E_FAIL;

	CComHeapPtr<WCHAR> pszCmdLine;
	if (!GetCurrentAddressText(pszCmdLine))
		return E_FAIL;

	PWCHAR args = PathGetArgsW(pszCmdLine);
	PathRemoveArgsW(pszCmdLine);
	PathUnquoteSpacesW(pszCmdLine);

	SHELLEXECUTEINFOW info = {
		sizeof(info),
		SEE_MASK_FLAG_NO_UI,
		m_hWnd
	};
	info.lpFile = pszCmdLine;
	info.lpParameters = args;
	info.nShow = SW_SHOWNORMAL;

	WCHAR dir[MAX_PATH] = L"";
	PIDLIST_ABSOLUTE pidl;
	if (SUCCEEDED(GetCurrentFolderPidl(&pidl)))
	{
		if (SHGetPathFromIDListW(pidl, dir) && PathIsDirectoryW(dir))
		{
			info.lpDirectory = dir;
		}
	}

	if (!::ShellExecuteExW(&info))
		return E_FAIL;

	// We want to put the original text of the address bar back once the command
	// is done executing.
	RefreshCurrentAddress();

	return S_OK;
}

/*
 * GetCurrentFolderPidl: Get the current folder or shell view as a pointer to
 *                       an absolute item ID list.
 * 
 * That is, a unique identifier of the current location used internally by the
 * Shell API.
 * 
 * See: https://learn.microsoft.com/en-us/previous-versions/windows/desktop/legacy/cc144089(v=vs.85)
 */
HRESULT CAddressBar::GetCurrentFolderPidl(PIDLIST_ABSOLUTE *pidlOut)
{
	return CEUtil::GetCurrentFolderPidl(m_pShellBrowser, pidlOut);
}

/*
 * GetCurrentFolderName: Get the display name of the current folder.
 * 
 * This is used as a fallback in case the path of the folder cannot be obtained,
 * or in the case of Known Folders which should always show their display name
 * (for example, the user's Documents folder).
 */
HRESULT CAddressBar::GetCurrentFolderName(WCHAR *pszName, long length)
{
	HRESULT hr = S_OK;

	CComPtr<IShellFolder> pShellFolder;
	PCITEMID_CHILD pidlChild;

	PIDLIST_ABSOLUTE pidlCurFolder;
	hr = GetCurrentFolderPidl(&pidlCurFolder);

	if (hr != S_OK)
		return hr;

	hr = SHBindToParent(
		pidlCurFolder,
		IID_IShellFolder,
		(void **)&pShellFolder,
		&pidlChild
	);

	if (hr != S_OK)
		return hr;

	STRRET ret;
	hr = pShellFolder->GetDisplayNameOf(
		pidlChild,
		CEUtil::GetCESettings().showFullAddress ? SHGDN_FORADDRESSBAR | SHGDN_FORPARSING : 0,
		&ret
	);

	if (hr != S_OK)
		return hr;

	hr = StrRetToBuf(&ret, pidlChild, pszName, length);

	if (hr != S_OK)
		return hr;

	return S_OK;
}