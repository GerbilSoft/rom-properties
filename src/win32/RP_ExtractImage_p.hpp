/***************************************************************************
 * ROM Properties Page shell extension. (Win32)                            *
 * RP_ExtractImage_p.hpp: IExtractImage implementation. (PRIVATE CLASS)    *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#pragma once

#include "RP_ExtractImage.hpp"
#include "CreateThumbnail.hpp"

class RP_ExtractImage::Private
{
public:
	explicit Private();

public:
	RP_DISABLE_COPY(Private)

public:
	// ROM filename from IPersistFile::Load()
	// NOTE: IPersistFile::Load() gets LPOLESTR, which is LPWSTR.
	std::wstring olefilename;

	// RomData object. Loaded in IPersistFile::Load().
	LibRpBase::RomDataPtr romData;

	// CreateThumbnail instance.
	CreateThumbnailNoAlpha thumbnailer;

	// Data from IExtractImage::GetLocation().
	SIZE rgSize;
	DWORD dwRecClrDepth;
	DWORD dwFlags;

public:
	/**
	 * Register the file type handler.
	 *
	 * Internal version; this only registers for a single Classes key.
	 * Called by the public version multiple times if a ProgID is registered.
	 *
	 * @param hkey_Assoc File association key to register under.
	 * @return ERROR_SUCCESS on success; Win32 error code on error.
	 */
	static LONG RegisterFileType(LibWin32UI::RegKey &hkey_Assoc);

	/**
	 * Unregister the file type handler.
	 *
	 * Internal version; this only unregisters for a single Classes key.
	 * Called by the public version multiple times if a ProgID is registered.
	 *
	 * @param hkey_Assoc File association key to unregister under.
	 * @return ERROR_SUCCESS on success; Win32 error code on error.
	 */
	static LONG UnregisterFileType(LibWin32UI::RegKey &hkey_Assoc);

private:
	/**
	 * Fallback image handler function. (internal)
	 * @param hkey_Assoc File association key to check.
	 * @param phBmpImage
	 * @return HRESULT.
	 */
	HRESULT Fallback_int(LibWin32UI::RegKey &hkey_Assoc, HBITMAP *phBmpImage);

public:
	/**
	 * Fallback image handler function.
	 * @param phBmpImage
	 * @return HRESULT.
	 */
	HRESULT Fallback(HBITMAP *phBmpImage);
};
