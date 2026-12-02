#pragma once

#ifndef _ADDRESSBAR_H
#define _ADDRESSBAR_H

#include "stdafx.h"
#include "framework.h"
#include "resource.h"
#include "ClassicExplorer_i.h"
#include "dllmain.h"
#include "util/util.h"
#include <string>

// Posted to self to navigate to the pidl selected from the dropdown
// (outside of the combobox's CBN_SELENDOK processing).
#define WM_NAVIGATE_PENDING (WM_APP + 10)

class CAddressBar : public CWindowImpl<CAddressBar>
{
	protected: // Class members:
		CWindow m_toolbar = nullptr;
		CComPtr<IShellBrowser> m_pShellBrowser = nullptr;

		HWND m_goButton = nullptr;
		HWND m_comboBox = nullptr;
		HWND m_comboBoxEditCtl = nullptr;

		bool m_showGoButton = false;

		HIMAGELIST m_himlGoInactive = nullptr;
		HIMAGELIST m_himlGoActive = nullptr;
		// 2K skin: padded copies registered as toolbar image list #1 (v5 icon position)
		HIMAGELIST m_himlGoInactivePadded = nullptr;
		HIMAGELIST m_himlGoActivePadded = nullptr;

		WCHAR m_displayName[1024] = { 0 };
		WCHAR m_currentPath[1024] = { 0 };
		PIDLIST_ABSOLUTE m_pidlPendingNav = nullptr;
		// _fFullListValid from browseui CAddressList: the dropdown contents stay
		// cached until navigation invalidates them.
		bool m_fDropdownValid = false;
		bool m_locationHasPhysicalPath = false;
		static std::wstring m_goText;
		ClassicExplorerTheme m_theme;

		// This Internet Explorer API is also compatible with File Explorer, and
		// provides useful events.
		CComPtr<IWebBrowser2> m_pWebBrowser = nullptr;

		friend class CAddressBarHostBand;

	public: // Window setup:
		// No CS_HREDRAW/CS_VREDRAW (ATL's default) — they force a full-window
		// repaint on every band resize. Band background is btnface, not white.
		DECLARE_WND_CLASS_EX(L"ClassicExplorer.AddressBar", CS_DBLCLKS, COLOR_BTNFACE)

		BEGIN_MSG_MAP(AddressBar)
			NOTIFY_CODE_HANDLER(NM_CLICK, OnComponentNotifyClick)
			MESSAGE_HANDLER(WM_CREATE, OnCreate)
			MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
			MESSAGE_HANDLER(WM_NOTIFY, OnNotify)
			MESSAGE_HANDLER(WM_COMMAND, OnCommand)
			MESSAGE_HANDLER(WM_NAVIGATE_PENDING, OnNavigatePending)
		END_MSG_MAP()

	public: // Exported functions:

		HWND GetToolbar(void)
		{
			return m_toolbar.m_hWnd;
		}

		void SetBrowsers(CComPtr<IShellBrowser> pShellBrowser, CComPtr<IWebBrowser2> pWebBrowser);

		HRESULT InitComboBox();
		HRESULT HandleNavigate();
		HRESULT RefreshCurrentAddress();
		BOOL GetCurrentAddressText(CComHeapPtr<WCHAR> &pszText);
		HRESULT STDMETHODCALLTYPE ShowFileNotFoundError(HRESULT hRet);
		HRESULT Execute();

	protected: // Message handlers:
		LRESULT OnComponentNotifyClick(WPARAM wParam, LPNMHDR notifyHeader, BOOL &bHandled);
		LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
		LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
		LRESULT OnNotify(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
		LRESULT OnCommand(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
		LRESULT OnNavigatePending(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	protected: // Miscellaneous functions:

		static LRESULT CALLBACK ComboboxSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
		static LRESULT CALLBACK RealComboboxSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

		LRESULT CreateGoButton();

		HRESULT GetCurrentFolderPidl(PIDLIST_ABSOLUTE *pidl);
		HRESULT GetCurrentFolderName(WCHAR *pszName, long length);
		LRESULT GetBooleanRegKey(PTCHAR key, bool* boolValue);

		HRESULT ParseAddress(PIDLIST_RELATIVE *pidlOut);
		HRESULT ExecuteCommandLine();

		// Dropdown population (port of browseui CSNSList::_Populate, snslist.cpp):
		HRESULT PopulateDropdown();
		void    PurgeDropdown();
		void    AddDropdownItem(PCIDLIST_ABSOLUTE pidl, int iInsert, int iIndent);
		void    FillOneLevel(int iItem, int iIndent, int iDepth);
		PIDLIST_ABSOLUTE GetDropdownItemPidl(int iItem);   // borrowed pointer, do not free
		int     GetDropdownItemIndent(int iItem);

		// Item painting (port of comctl32 v5 ComboEx_OnDrawItem):
		void    DrawComboItem(LPDRAWITEMSTRUCT pdis);
};

#endif // _ADDRESSBAR_H