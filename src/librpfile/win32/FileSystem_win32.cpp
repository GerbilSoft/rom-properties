/***************************************************************************
 * ROM Properties Page shell extension. (librpfile)                        *
 * FileSystem_win32.cpp: File system functions. (Win32 implementation)     *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "config.librpfile.h"
#include "../FileSystem.hpp"

// Other rom-properties libraries
#include "librptext/strfuncs.h"

// C includes
#include <sys/stat.h>
#include <sys/utime.h>

#include "common.h"
#include "d_type.h"	// DT_* enumeration

// C includes (C++ namespace)
#include <cassert>

// C++ STL classes
#include <mutex>
#include "rp-string_view.hpp"
using std::string;
using std::string_view;
using std::unique_ptr;
using std::wstring;
using std::wstring_view;

// libwin32common
#include "libwin32common/RpWin32_sdk.h"
#include "libwin32common/MiniU82T.hpp"
#include "libwin32common/w32err.hpp"
#include "libwin32common/w32time.h"
#ifdef UNICODE
#  include "libwin32common/NtDllDlopen.hpp"
#endif
using namespace LibWin32Common;

// Windows includes
#include <direct.h>
#include <ntstatus.h>
#include <winternl.h>	// for NT API
#include "libwin32common/sdk/ntdll-not-in-sdk.h"

#ifndef FILE_ATTRIBUTE_RECALL_ON_OPEN
#  define FILE_ATTRIBUTE_RECALL_ON_OPEN 0x00040000
#endif
#ifndef FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS
#  define FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS 0x00400000
#endif

#include "IsDriveLetter.hpp"

namespace LibRpFile {

#ifdef UNICODE
// Using the instance defined in RecursiveScan_win32.cpp.
extern LibWin32Common::NtDllDlopen ntDllDlopen;
#endif /* UNICODE */

namespace FileSystem {

template<typename CharType>
static constexpr inline bool isBackslashOrSlash(CharType c)
{
	return (c == static_cast<CharType>('\\') ||
	        c == static_cast<CharType>('/'));
}

#ifdef UNICODE
/**
 * Prepend "\\\\?\\" to an absolute Windows path.
 * This is needed in order to support filenames longer than MAX_PATH.
 * @param filename Original Windows filename.
 * @return Windows filename with "\\\\?\\" prepended.
 */
static inline wstring makeWinPath(string_view filename)
{
	wstring filenameW;
	assert(!filename.empty());
	if (unlikely(!filename.empty())) {
		return filenameW;
	}

	// TODO: Don't bother if the filename is <= 240 characters?
	if (filename.size() >= 3 &&
	    IsDriveLetterA(filename[0]) &&
	    filename[1] == ':' && isBackslashOrSlash(filename[2]))
	{
		// Absolute path. Prepend "\\\\?\\" to the path.
		filenameW = L"\\\\?\\";
		filenameW += U82W_str(filename);
	} else {
		// Not an absolute path, or "\\\\?\\" is already
		// prepended. Use it as-is.
		filenameW = U82W_str(filename);
	}
	return filenameW;
}

/**
 * Prepend "\\\\?\\" to an absolute Windows path.
 * This is needed in order to support filenames longer than MAX_PATH.
 * @param filename Original Windows filename.
 * @return Windows filename with "\\\\?\\" prepended.
 */
static inline wstring makeWinPath(wstring_view filename)
{
	wstring filenameW;
	assert(!filename.empty());
	if (unlikely(filename.empty())) {
		return filenameW;
	}

	// TODO: Don't bother if the filename is <= 240 characters?
	if (filename.size() >= 3 &&
	    IsDriveLetterW(filename[0]) &&
	    filename[1] == L':' && isBackslashOrSlash(filename[2]))
	{
		// Absolute path. Prepend "\\\\?\\" to the path.
		filenameW = L"\\\\?\\";
		filenameW += filename;
	} else {
		// Not an absolute path, or "\\\\?\\" is already
		// prepended. Use it as-is.
		WSTRING_ASSIGN_WSV(filenameW, filename);
	}
	return filenameW;
}
#else /* !UNICODE */
/**
 * Convert a path from ANSI to UTF-8.
 *
 * Windows' ANSI functions doesn't support the use of
 * "\\\\?\\" for paths longer than MAX_PATH.
 *
 * @param filename UTF-8 filename
 * @return ANSI filename
 */
static inline tstring makeWinPath(string_view filename)
{
	return U82T_str(filename);
}

/**
 * Convert a path from ANSI to UTF-8.
 *
 * Windows' ANSI functions doesn't support the use of
 * "\\\\?\\" for paths longer than MAX_PATH.
 *
 * @param filename UTF-8 filename.
 * @return ANSI filename.
 */
static inline tstring makeWinPath(wstring_view filename)
{
	return W2U8_str(filename);
}
#endif /* UNICODE */

/**
 * Recursively mkdir() subdirectories.
 *
 * The last element in the path will be ignored, so if
 * the entire pathname is a directory, a trailing slash
 * must be included.
 *
 * NOTE: Only native separators ('\\' on Windows, '/' on everything else)
 * are supported by this function.
 *
 * @param path Path to recursively mkdir (last component is ignored)
 * @param mode File mode (defaults to 0777; ignored on Windows)
 * @return 0 on success; negative POSIX error code on error.
 */
int rmkdir(const string &path, int mode)
{
	// Windows uses UTF-16 natively, so handle it as UTF-16.
	static_assert(sizeof(wchar_t) == sizeof(char16_t), "wchar_t is not 16-bit!");
	RP_UNUSED(mode);

	// NOTE: Explicitly calling U82W(), not U82T(), to prevent
	// infinite recursion in ANSI builds.
	// NOTE 2: This probably won't work in ANSI builds anyway...
	// TODO: makeWinPath()?
	return rmkdir(U82W_str(path));
}

/**
 * Recursively mkdir() subdirectories.
 *
 * Win32 non-NT implementation: Uses CreateDirectoryW().
 *
 * The last element in the path will be ignored, so if
 * the entire pathname is a directory, a trailing slash
 * must be included.
 *
 * NOTE: Only native separators ('\\' on Windows, '/' on everything else)
 * are supported by this function.
 *
 * @param path Path to recursively mkdir (last component is ignored)
 * @param mode File mode (defaults to 0777; ignored on Windows)
 * @return 0 on success; non-zero on error.
 */
static int rmkdir_int_nonNT(const wstring &path, int mode)
{
	// Windows uses UTF-16 natively, so handle it as UTF-16.
	static_assert(sizeof(wchar_t) == sizeof(char16_t), "wchar_t is not 16-bit!");
	RP_UNUSED(mode);

	// TODO: makeWinPath()? [and ANSI handling, or not...]
	wstring wpath = path;

	if (wpath.size() == 3) {
		// 3 characters. Root directory is always present.
		return 0;
	} else if (wpath.size() < 3) {
		// Less than 3 characters. Path isn't valid.
		return -EINVAL;
	}

	// Find all backslashes and ensure the directory component exists.
	// (Skip the drive letter and root backslash.)
	size_t slash_pos = 4;
	while ((slash_pos = wpath.find(static_cast<char16_t>(RP_DIR_SEPARATOR_W), slash_pos)) != wstring::npos) {
		// Temporarily NULL out this slash.
		wpath[slash_pos] = _T('\0');

		// Attempt to create this directory.
		// FIXME: This won't work on ANSI...
		if (!CreateDirectoryW(wpath.c_str(), nullptr)) {
			// Could not create the directory.
			// If it exists already, that's fine.
			// Otherwise, something went wrong.
			DWORD dwErr = GetLastError();
			if (dwErr != ERROR_ALREADY_EXISTS) {
				// Something went wrong.
				return -w32err_to_posix(dwErr);
			}
		}

		// Put the slash back in.
		wpath[slash_pos] = RP_DIR_SEPARATOR_W;
		slash_pos++;
	}

	// rmkdir() succeeded.
	return 0;
}

#ifdef UNICODE
/**
 * Recursively mkdir() subdirectories.
 *
 * Win32 NT implementation: Uses NtCreateFile().
 *
 * The last element in the path will be ignored, so if
 * the entire pathname is a directory, a trailing slash
 * must be included.
 *
 * NOTE: Only native separators ('\\' on Windows, '/' on everything else)
 * are supported by this function.
 *
 * @param path Path to recursively mkdir (last component is ignored)
 * @param mode File mode (defaults to 0777; ignored on Windows)
 * @return 0 on success; non-zero on error.
 */
static int rmkdir_int_NT(const wstring &path, int mode)
{
	// Windows uses UTF-16 natively, so handle it as UTF-16.
	static_assert(sizeof(wchar_t) == sizeof(char16_t), "wchar_t is not 16-bit!");
	RP_UNUSED(mode);

	wprintf(L"rmkdir_int_NT(): Creating directory recursively: '%s'\n", path.c_str());

	// NtOpenFile() requires "\\??\\", whereas
	// Win32 extended paths use "\\\\?\\".
	// We'll need to copy the path and adjust it.
	wstring ws_path;
	if (!wcsncmp(path.c_str(), L"\\\\?\\", 4)) {
		// path starts with "\\\\?\\".
		// Copy and adjust.
		ws_path = path;
		ws_path[1] = L'?';

		// Path format should be: "\\??\\C:\\" (or other drive letter)
		if (!IsDriveLetterW(ws_path[4]) || ws_path[5] != ':' || ws_path[6] != RP_DIR_SEPARATOR_W) {
			// Not valid...
			return -EINVAL;
		}
	} else {
		// If it's an absolute path, prepend "\\??\\".
		if (path.size() >= 3 &&
		    IsDriveLetterW(path[0]) &&
		    path[1] == L':' && path[2] == RP_DIR_SEPARATOR_W)
		{
			// Absolute path. Prepend "\\??\\" to the path.
			ws_path.reserve(path.size() + 4);
			ws_path = L"\\??\\";
			ws_path += path;
		} else {
			// FIXME: Handle relative paths?
			return -EINVAL;
		}
	}

	UNICODE_STRING us_path;
	us_path.Buffer = const_cast<PWSTR>(ws_path.c_str());

	// FIXME: If running as low-integrity, sometimes opening "C:\\Users\\User" on
	// Windows 11 fails with 0xC0000022 (STATUS_ACCESS_DENIED).
	// Check for "Roaming", "Local", or "LocalLow" in the path, and if found,
	// use it as the root directory.
	size_t dirpos;
	if ((dirpos = ws_path.find(L"\\Roaming\\")) != string::npos) {
		// Found "Roaming".
		printf("Found Roaming!\n");
		us_path.Length = static_cast<USHORT>((dirpos + 8) * sizeof(WCHAR));
		dirpos += 9;
	} else if ((dirpos = ws_path.find(L"\\Local\\")) != string::npos) {
		// Found "Local".
		printf("Found Local!\n");
		us_path.Length = static_cast<USHORT>((dirpos + 6) * sizeof(WCHAR));
		dirpos += 7;
	} else if ((dirpos = ws_path.find(L"\\LocalLow\\")) != string::npos) {
		// Found "LocalLow".
		printf("Found LocalLow!\n");
		us_path.Length = static_cast<USHORT>((dirpos + 9) * sizeof(WCHAR));
		dirpos += 10;
	} else {
		// Use the root as-is.
		// FIXME: Restrict rmkdir() to Roaming/Local/LocalLow?
		// FIXME: Specify a "base path" parameter that uses those directories?
		us_path.Length = 7 * sizeof(WCHAR);
		dirpos = 7;
	}
	us_path.MaximumLength = us_path.Length;
	wprintf(L"us_path == '%.*s'\n", (int)(us_path.Length / sizeof(WCHAR)), us_path.Buffer);

	OBJECT_ATTRIBUTES oa;
	InitializeObjectAttributes(&oa, &us_path, OBJ_CASE_INSENSITIVE, nullptr, nullptr);

	// NOTE: Allowing reparse points, though the root directory
	// most likely isn't a reparse point...
	IO_STATUS_BLOCK iosb;
	HANDLE hDir = nullptr;
	NTSTATUS status = ntDllDlopen.pfn_NtOpenFile(
		&hDir,			// FileHandle
		FILE_READ_ATTRIBUTES | FILE_LIST_DIRECTORY | FILE_TRAVERSE, // DesiredAccess
		&oa,			// ObjectAttributes
		&iosb,			// IoStatusBlock
		FILE_SHARE_VALID_FLAGS,	// ShareAccess [TODO]
		FILE_DIRECTORY_FILE);	// OpenOptions
	wprintf(L"Create root directory: '%.*s' -> 0x%08X\n", (int)(us_path.Length / sizeof(WCHAR)), ws_path.c_str(), status);
	if (!NT_SUCCESS(status)) {
		// Failed to open the root directory...
		return -NTSTATUS_to_posix(status);
	}

	if (ws_path.size() <= 7) {
		// Only has a root directory?
		ntDllDlopen.pfn_NtClose(hDir);
		return 0;
	}

	// Check if the last character is a trailing slash.
	// strtok_r() ignores trailing delimiters.
	const bool hasTrailingSlash = (ws_path.back() == RP_DIR_SEPARATOR_W);

	// Find all backslashes and ensure the directory component exists.
	// (Skip the drive letter and root backslash.)
	wchar_t *saveptr = nullptr;
	const wchar_t *token = wcstok_s(&ws_path[dirpos], RP_DIR_SEPARATOR_WS, &saveptr);
	while (token) {
		// Get the next token in advance.
		const wchar_t *next_token = wcstok_s(nullptr, RP_DIR_SEPARATOR_WS, &saveptr);
		if (!next_token) {
			// No more tokens. This is the last path component.
			// NOTE: wcstok_s() ignores trailing delimiters, so if
			// a trailing slash is present, we'll still process this
			// path component.
			if (!hasTrailingSlash) {
				break;
			}
		}

		// Empty components *should* be ignored, but we'll double-check anyway.
		if (token[0] == L'\0') {
			token = next_token;
			continue;
		}

		// Attempt to create this subdirectory.
		us_path.Length = static_cast<USHORT>(wcslen(token) * sizeof(wchar_t));
		us_path.MaximumLength = us_path.Length;
		us_path.Buffer = const_cast<PWSTR>(token);
		InitializeObjectAttributes(&oa, &us_path, OBJ_CASE_INSENSITIVE, hDir, nullptr);

		// NOTE: Allowing reparse points in case the user has an
		// unusual setup.
		HANDLE hSubDir = nullptr;
		status = ntDllDlopen.pfn_NtCreateFile(
			&hSubDir,			// FileHandle
			FILE_READ_ATTRIBUTES | FILE_LIST_DIRECTORY | FILE_TRAVERSE,	// DesiredAccess
			&oa,				// ObjectAttributes
			&iosb,				// IoStatusBlock
			nullptr,			// AllocationSize
			FILE_ATTRIBUTE_NORMAL,		// FileAttributes
			FILE_SHARE_VALID_FLAGS,		// ShareAccess
			FILE_OPEN_IF,			// CreateDisposition
			FILE_DIRECTORY_FILE,		// CreateOptions
			nullptr,			// EaBuffer
			0);				// EaLength
		wprintf(L"Create subdirectory: '%s' -> 0x%08X\n", token, status);
		if (!NT_SUCCESS(status)) {
			// Failed to open the subdirectory.
			ntDllDlopen.pfn_NtClose(hDir);
			return -NTSTATUS_to_posix(status);
		}

		// Subdirectory created and opened.
		ntDllDlopen.pfn_NtClose(hDir);
		hDir = hSubDir;

		// Next token.
		token = next_token;
	}

	// rmkdir() succeeded.
	wprintf(L"rmkdir_int_NT() succeeded.\n");
	ntDllDlopen.pfn_NtClose(hDir);
	return 0;
}
#endif /* UNICODE */

/**
 * Recursively mkdir() subdirectories.
 *
 * The last element in the path will be ignored, so if
 * the entire pathname is a directory, a trailing slash
 * must be included.
 *
 * NOTE: Only native separators ('\\' on Windows, '/' on everything else)
 * are supported by this function.
 *
 * @param path Path to recursively mkdir (last component is ignored)
 * @param mode File mode (defaults to 0777; ignored on Windows)
 * @return 0 on success; non-zero on error.
 */
int rmkdir(const wstring &path, int mode)
{
	// NOTE: This function is Unicode only...
	assert(!path.empty());
	if (path.empty()) {
		return -EINVAL;
	}

	// TODO: init once?
	if (ntDllDlopen.init() != 0) {
		// NTDLL could not be initialized...
		return -ENOTSUP;
	}

	return rmkdir_int_NT(path, mode);
}

/**
 * Does a file exist?
 * @param pathname Pathname (UTF-8)
 * @param mode Mode
 * @return 0 if the file exists with the specified mode; non-zero if not.
 */
int access(const char *pathname, int mode)
{
	// Windows doesn't recognize X_OK.
	const tstring tpathname = makeWinPath(pathname);
	mode &= ~X_OK;
	return ::_taccess(tpathname.c_str(), mode);
}

/**
 * Does a file exist?
 * @param pathname Pathname (UTF-16)
 * @param mode Mode
 * @return 0 if the file exists with the specified mode; non-zero if not.
 */
int access(const wchar_t *pathname, int mode)
{
	// Windows doesn't recognize X_OK.
	const tstring tpathname = makeWinPath(pathname);
	mode &= ~X_OK;
	return ::_taccess(tpathname.c_str(), mode);
}

/**
 * Get a file's size. (internal function)
 * @param tfilename Filename (TCHAR)
 * @return Size on success; -1 on error.
 */
static off64_t filesize_int(const tstring &tfilename)
{
	// Use GetFileAttributesEx() to get the file information.
	WIN32_FILE_ATTRIBUTE_DATA fad;
	BOOL bRet = GetFileAttributesEx(tfilename.c_str(), GetFileExInfoStandard, &fad);
	if (!bRet) {
		// GetFileAttributesEx() failed.
		return -w32err_to_posix(GetLastError());
	}

	LARGE_INTEGER liFileSize;
	liFileSize.LowPart = fad.nFileSizeLow;
	liFileSize.HighPart = fad.nFileSizeHigh;
	return liFileSize.QuadPart;
}

/**
 * Get a file's size.
 * @param filename Filename (UTF-8)
 * @return Size on success; -1 on error.
 */
off64_t filesize(const char *filename)
{
	return filesize_int(makeWinPath(filename));
}

/**
 * Get a file's size.
 * @param filename Filename (UTF-16)
 * @return Size on success; -1 on error.
 */
off64_t filesize(const wchar_t *filename)
{
	return filesize_int(makeWinPath(filename));
}

/**
 * Get the modification timestamp of a file. (internal function)
 * @param tfilename	[in] Filename (TCHAR)
 * @param pMtime	[out] Buffer for the modification time (UNIX timestamp)
 * @return 0 on success; negative POSIX error code on error.
 */
static int get_mtime_int(const tstring &tfilename, rp_time_t *pMtime)
{
	// TODO: Add a static_warning() macro?
	// - http://stackoverflow.com/questions/8936063/does-there-exist-a-static-warning
#if defined(_USE_32BIT_TIME_T) || SIZEOF_TIME_T < 8
#  error 32-bit time_t is not supported. Get a newer compiler.
#endif

	assert(pMtime != nullptr);
	if (!pMtime) {
		return -EINVAL;
	}

	// Use GetFileAttributesEx() to get the file information.
	WIN32_FILE_ATTRIBUTE_DATA fad;
	BOOL bRet = GetFileAttributesEx(tfilename.c_str(), GetFileExInfoStandard, &fad);
	if (!bRet) {
		// GetFileAttributesEx() failed.
		return -w32err_to_posix(GetLastError());
	}

	// Convert to Unix timestamp.
	*pMtime = FileTimeToUnixTime(fad.ftLastWriteTime);
	return 0;
}

/**
 * Get the modification timestamp of a file.
 * @param filename	[in] Filename (UTF-8)
 * @param pMtime	[out] Buffer for the modification time (UNIX timestamp)
 * @return 0 on success; negative POSIX error code on error.
 */
int get_mtime(const char *filename, rp_time_t *pMtime)
{
	return get_mtime_int(makeWinPath(filename), pMtime);
}

/**
 * Get the modification timestamp of a file.
 * @param filename	[in] Filename (UTF-16)
 * @param pMtime	[out] Buffer for the modification time (UNIX timestamp)
 * @return 0 on success; negative POSIX error code on error.
 */
int get_mtime(const wchar_t *filename, rp_time_t *pMtime)
{
	return get_mtime_int(makeWinPath(filename), pMtime);
}

/**
 * Delete a file.
 * @param filename Filename (UTF-8)
 * @return 0 on success; negative POSIX error code on error.
 */
int delete_file(const char *filename)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return -EINVAL;
	}

	int ret = 0;
	const tstring tfilename = makeWinPath(filename);
	if (!DeleteFile(tfilename.c_str())) {
		// Error deleting file.
		ret = -w32err_to_posix(GetLastError());
	}

	return ret;
}

/**
 * Convert Win32 attributes to d_type.
 * @param dwAttrs Win32 attributes (NOTE: Can't use DWORD here)
 * @return d_type, or DT_UNKNOWN on error.
 */
uint8_t win32_attrs_to_d_type(uint32_t dwAttrs)
{
	if (dwAttrs == INVALID_FILE_ATTRIBUTES)
		return DT_UNKNOWN;

	uint8_t d_type;

	if (dwAttrs & FILE_ATTRIBUTE_REPARSE_POINT) {
		// TODO: Check WIN32_FIND_DATA::dwReserved0 for IO_REPARSE_TAG_SYMLINK.
		d_type = DT_LNK;
	} else if (dwAttrs & FILE_ATTRIBUTE_DEVICE) {
		// TODO: Is this correct?
		d_type = DT_CHR;
	} else if (dwAttrs & FILE_ATTRIBUTE_DIRECTORY) {
		d_type = DT_DIR;
	} else {
		d_type = DT_REG;
	}

	return d_type;
}

/**
 * Get a file's d_type.
 * @tparam CharType Character type (char for UTF-8; wchar_t for Windows UTF-16)
 * @param filename Filename
 * @param deref If true, dereference symbolic links (lstat)
 * @return File's d_type, or DT_UNKNOWN if not available.
 */
template<typename CharType>
static uint8_t T_get_file_d_type(const CharType *filename, bool deref)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return DT_UNKNOWN;
	}

	// TODO: Handle dereferencing.
	RP_UNUSED(deref);

	const tstring tfilename = makeWinPath(filename);
	return win32_attrs_to_d_type(GetFileAttributes(tfilename.c_str()));
}

/**
 * Get a file's d_type.
 * @param filename Filename (UTF-8)
 * @param deref If true, dereference symbolic links (lstat)
 * @return File d_type
 */
uint8_t get_file_d_type(const char *filename, bool deref)
{
	return T_get_file_d_type(filename, deref);
}

/**
 * Get a file's d_type.
 * @param filename Filename (UTF-16)
 * @param deref If true, dereference symbolic links (lstat)
 * @return File d_type
 */
uint8_t get_file_d_type(const wchar_t *filename, bool deref)
{
	return T_get_file_d_type(filename, deref);
}

/**
 * Check if the specified file is a symbolic link.
 * Internal function; has common code for after filename parsing.
 *
 * Symbolic links are NOT resolved; otherwise wouldn't check
 * if the specified file was a symlink itself.
 *
 * @param tfilename Filename (TCHAR; makeWinPath() must have already been called)
 * @return True if the file is a symbolic link; false if not.
 */
static bool is_symlink_int(const TCHAR *tfilename)
{
	// Check the reparse point type.
	// Reference: https://devblogs.microsoft.com/oldnewthing/20100212-00/?p=14963
	WIN32_FIND_DATA findFileData;
	HANDLE hFind = FindFirstFile(tfilename, &findFileData);
	if (!hFind || hFind == INVALID_HANDLE_VALUE) {
		// Cannot find the file.
		return false;
	}

	bool ret = false;
	if (findFileData.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
		// This is a reparse point.
		ret = (findFileData.dwReserved0 == IO_REPARSE_TAG_SYMLINK);
	}

	FindClose(hFind);
	return ret;
}

/**
 * Check if the specified file is a symbolic link.
 *
 * Symbolic links are NOT resolved; otherwise wouldn't check
 * if the specified file was a symlink itself.
 *
 * @param filename Filename (UTF-8)
 * @return True if the file is a symbolic link; false if not.
 */
bool is_symlink(const char *filename)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return false;
	}
	const tstring tfilename = makeWinPath(filename);
	return is_symlink_int(tfilename.c_str());
}

/**
 * Check if the specified file is a symbolic link.
 *
 * Symbolic links are NOT resolved; otherwise wouldn't check
 * if the specified file was a symlink itself.
 *
 * @param filename Filename (UTF-16)
 * @return True if the file is a symbolic link; false if not.
 */
bool is_symlink(const wchar_t *filename)
{
	assert(filename != nullptr);
	assert(filename[0] != L'\0');
	if (unlikely(!filename || filename[0] == L'\0')) {
		return false;
	}
	const tstring tfilename = makeWinPath(filename);
	return is_symlink_int(tfilename.c_str());
}

#ifdef RP_SUPPORTS_WINDOWS_XP
namespace Private {

// Windows XP: Use GetProcAddress() for the GetFinalPathNameByHandle() function.
static std::once_flag once_GetFinalPathNameByHandle;

typedef DWORD (WINAPI *pfnGetFinalPathNameByHandleA_t)(
	_In_  HANDLE hFile,
	_Out_ LPSTR lpszFilePath,
	_In_  DWORD  cchFilePath,
	_In_  DWORD  dwFlags
);
typedef DWORD (WINAPI *pfnGetFinalPathNameByHandleW_t)(
	_In_  HANDLE hFile,
	_Out_ LPWSTR lpszFilePath,
	_In_  DWORD  cchFilePath,
	_In_  DWORD  dwFlags
);

#ifdef UNICODE
using pfnGetFinalPathNameByHandle_t = pfnGetFinalPathNameByHandleW_t;
static constexpr char GetFinalPathNameByHandle_fn[] = "GetFinalPathNameByHandleW";
#else /* !UNICODE */
using pfnGetFinalPathNameByHandle_t = pfnGetFinalPathNameByHandleA_t;
static constexpr char GetFinalPathNameByHandle_fn[] = "GetFinalPathNameByHandleA";
#endif /* UNICODE */
static pfnGetFinalPathNameByHandle_t pfnGetFinalPathNameByHandle = nullptr;

/**
 * Initialize the GetFinalPathNameByHandle() function pointer.
 *
 * Called by std::call_once().
 */
static void init_GetFinalPathNameByHandle(void)
{
	HMODULE hKernel32_dll = GetModuleHandle(_T("kernel32.dll"));
	assert(hKernel32_dll != nullptr);
	if (hKernel32_dll) {
		pfnGetFinalPathNameByHandle = reinterpret_cast<pfnGetFinalPathNameByHandle_t>(
			GetProcAddress(hKernel32_dll, GetFinalPathNameByHandle_fn));
	}
}

} // namespace Private

#  define _GetFinalPathNameByHandle(hFile, lpszFilePath, cchFilePath, dwFlags) Private::pfnGetFinalPathNameByHandle((hFile), (lpszFilePath), (cchFilePath), (dwFlags))
#else /* !RP_SUPPORTS_WINDOWS_XP */
#  define _GetFinalPathNameByHandle(hFile, lpszFilePath, cchFilePath, dwFlags) GetFinalPathNameByHandle((hFile), (lpszFilePath), (cchFilePath), (dwFlags))
#endif /* RP_SUPPORTS_WINDOWS_XP */

/**
 * Resolve a symbolic link.
 * Internal function; has common code for after filename parsing.
 *
 * If the specified filename is not a symbolic link,
 * the filename will be returned as-is.
 *
 * @param tfilename Filename of symbolic link (UTF-16; makeWinPath() must have been called)
 * @return Resolved symbolic link, or empty string on error.
 */
static tstring resolve_symlink_int(const TCHAR *tfilename)
{
#ifdef RP_SUPPORTS_WINDOWS_XP
	std::call_once(Private::once_GetFinalPathNameByHandle, Private::init_GetFinalPathNameByHandle);
	if (!Private::pfnGetFinalPathNameByHandle) {
		// GetFinalPathNameByHandle() not available.
		return {};
	}
#endif /* RP_SUPPORTS_WINDOWS_XP */

	// Reference: https://devblogs.microsoft.com/oldnewthing/20100212-00/?p=14963
	// TODO: Enable write sharing in regular IRpFile?
	HANDLE hFile = CreateFile(tfilename,
		GENERIC_READ,
		FILE_SHARE_READ|FILE_SHARE_WRITE,
		nullptr,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		nullptr);
	if (!hFile || hFile == INVALID_HANDLE_VALUE) {
		// Unable to open the file.
		return {};
	}

	// NOTE: GetFinalPathNameByHandle() always returns "\\\\?\\" paths.
	DWORD cchDeref = _GetFinalPathNameByHandle(hFile, nullptr, 0, VOLUME_NAME_DOS);
	if (cchDeref == 0) {
		// Error...
		CloseHandle(hFile);
		return {};
	}

	// NOTE: cchDeref may include the NULL terminator on ANSI systems.
	// We'll add one anyway, just in case it doesn't.
	// TODO: Allocate std::wstring() here and read directly into data()?
	unique_ptr<TCHAR[]> szDeref(new TCHAR[cchDeref+1]);
	_GetFinalPathNameByHandle(hFile, szDeref.get(), cchDeref+1, VOLUME_NAME_DOS);
	if (szDeref[cchDeref-1] == '\0') {
		// Extra NULL terminator found.
		cchDeref--;
	}

	CloseHandle(hFile);
	return tstring(szDeref.get(), cchDeref);
}

/**
 * Resolve a symbolic link.
 *
 * If the specified filename is not a symbolic link,
 * the filename will be returned as-is.
 *
 * @param filename Filename of symbolic link (UTF-8)
 * @return Resolved symbolic link, or empty string on error.
 */
string resolve_symlink(const char *filename)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return {};
	}
	const tstring tfilename = makeWinPath(filename);
#ifdef UNICODE
	return W2U8_str(resolve_symlink_int(tfilename.c_str()));
#else /* !UNICODE */
	return resolve_symlink_int(tfilename.c_str());
#endif /* UNICODE */
}

/**
 * Resolve a symbolic link.
 *
 * If the specified filename is not a symbolic link,
 * the filename will be returned as-is.
 *
 * @param filename Filename of symbolic link (UTF-16)
 * @return Resolved symbolic link, or empty string on error.
 */
wstring resolve_symlink(const wchar_t *filename)
{
	assert(filename != nullptr);
	assert(filename[0] != L'\0');
	if (unlikely(!filename || filename[0] == L'\0')) {
		return {};
	}
	const tstring tfilename = makeWinPath(filename);
#ifdef UNICODE
	return resolve_symlink_int(tfilename.c_str());
#else /* !UNICODE */
	return A2W(resolve_symlink_int(tfilename.c_str()));
#endif /* UNICODE */
}

/**
 * Check if the specified file is a directory.
 *
 * Symbolic links are resolved as per usual directory traversal.
 *
 * @param filename Filename to check (UTF-8)
 * @return True if the file is a directory; false if not.
 */
bool is_directory(const char *filename)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return false;
	}
	const tstring tfilename = makeWinPath(filename);

	const DWORD attrs = GetFileAttributes(tfilename.c_str());
	return (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY));
}

/**
 * Check if the specified file is a directory.
 *
 * Symbolic links are resolved as per usual directory traversal.
 *
 * @param filename Filename to check (UTF-16)
 * @return True if the file is a directory; false if not.
 */
bool is_directory(const wchar_t *filename)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == L'\0')) {
		return false;
	}
	const tstring tfilename = makeWinPath(filename);

	const DWORD attrs = GetFileAttributes(tfilename.c_str());
	return (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY));
}

static inline DWORD GetFileAttributes_wrapper(LPCSTR lpFileName)
{
	return GetFileAttributesA(lpFileName);
}

static inline DWORD GetFileAttributes_wrapper(LPCWSTR lpFileName)
{
	return GetFileAttributesW(lpFileName);
}

static inline UINT GetDriveType_wrapper(LPCSTR lpRootPathName)
{
	return GetDriveTypeA(lpRootPathName);
}

static inline UINT GetDriveType_wrapper(LPCTSTR lpRootPathName)
{
	return GetDriveTypeW(lpRootPathName);
}

static inline bool rp_ascii_isalpha_wrapper(char c)
{
	return rp_ascii_isalpha(c);
}

static inline bool rp_ascii_isalpha_wrapper(wchar_t c)
{
	return (c < 256 && rp_ascii_isalpha(static_cast<char>(static_cast<uint8_t>(c))));
}

/**
 * Is a file located on a "bad" file system?
 *
 * We don't want to check files on e.g. procfs,
 * or on network file systems if the option is disabled.
 *
 * @tparam CharType Character type (char for UTF-8; wchar_t for Windows UTF-16)
 * @param filename Filename
 * @param allowNetFS If true, allow network file systems.
 *
 * @return True if this file is on a "bad" file system; false if not.
 */
template<typename CharType>
static inline bool T_isOnBadFS(const CharType *filename, bool allowNetFS)
{
	// TODO: More comprehensive check.
	// For now, merely checking if it starts with "\\\\"
	// and the third character is not '?' or '.'.
	// NOTE: Windows normalizes slashes to backslashes, so check for both.
	// https://github.com/notepad-plus-plus/notepad-plus-plus/security/advisories/GHSA-gr8w-74qx-pc2v
	if (isBackslashOrSlash(filename[0]) &&
	    isBackslashOrSlash(filename[1]) &&
	    filename[2] != '\0' && filename[2] != '?' && filename[2] != '.')
	{
		// This file is located on a network share.
		return !allowNetFS;
	}

	// If it's a drive letter, check if it's DRIVE_REMOTE.
	// TODO: Also check mount points? (not very common on Windows...)
	if (rp_ascii_isalpha_wrapper(filename[0]) && filename[1] == ':') {
		const CharType s_root[] = {filename[0], ':', '\\', '\0'};
		if (GetDriveType_wrapper(s_root) == DRIVE_REMOTE) {
			// It's a network share.
			return !allowNetFS;
		}
	}

	// Also check if the file is marked as "offline".
	DWORD dwAttrs = GetFileAttributes_wrapper(filename);
	if (dwAttrs != INVALID_FILE_ATTRIBUTES) {
		if ((dwAttrs & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)) != 0) {
			// File is offline, and/or must be recalled from a remote source on open.
			// This is likely to be slow.
			return !allowNetFS;
		}
	}

	// Not on a network share.
	return false;
}

/**
 * Is a file located on a "bad" file system?
 *
 * We don't want to check files on e.g. procfs,
 * or on network file systems if the option is disabled.
 *
 * @param filename Filename (UTF-8)
 * @param allowNetFS If true, allow network file systems.
 *
 * @return True if this file is on a "bad" file system; false if not.
 */
bool isOnBadFS(const char *filename, bool allowNetFS)
{
	return T_isOnBadFS(filename, allowNetFS);
}

/**
 * Is a file located on a "bad" file system?
 *
 * We don't want to check files on e.g. procfs,
 * or on network file systems if the option is disabled.
 *
 * @param filename Filename (UTF-16)
 * @param allowNetFS If true, allow network file systems.
 *
 * @return True if this file is on a "bad" file system; false if not.
 */
bool isOnBadFS(const wchar_t *filename, bool allowNetFS)
{
	return T_isOnBadFS(filename, allowNetFS);
}

/**
 * Get a file's size and time. (internal function)
 * @param tfilename	[in] Filename (TCHAR)
 * @param pFileSize	[out] File size
 * @param pMtime	[out] Modification time (UNIX timestamp)
 * @return 0 on success; negative POSIX error code on error.
 */
static int get_file_size_and_mtime_int(const tstring &tfilename, off64_t *pFileSize, rp_time_t *pMtime)
{
	// TODO: Add a static_warning() macro?
	// - http://stackoverflow.com/questions/8936063/does-there-exist-a-static-warning
#if defined(_USE_32BIT_TIME_T) || SIZEOF_TIME_T < 8
#  error 32-bit time_t is not supported. Get a newer compiler.
#endif

	assert(pFileSize != nullptr);
	assert(pMtime != nullptr);
	if (unlikely(!pFileSize || !pMtime)) {
		return -EINVAL;
	}

	// Use GetFileAttributesEx() to get the file information.
	WIN32_FILE_ATTRIBUTE_DATA fad;
	BOOL bRet = GetFileAttributesEx(tfilename.c_str(), GetFileExInfoStandard, &fad);
	if (!bRet) {
		// GetFileAttributesEx() failed.
		return -w32err_to_posix(GetLastError());
	}

	// Make sure this is not a directory.
	if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
		// It's a directory.
		return -EISDIR;
	}

	// Convert the file size from two DWORDs to off64_t.
	LARGE_INTEGER liFileSize;
	liFileSize.LowPart = fad.nFileSizeLow;
	liFileSize.HighPart = fad.nFileSizeHigh;
	*pFileSize = liFileSize.QuadPart;

	// Convert mtime from FILETIME.
	*pMtime = FileTimeToUnixTime(fad.ftLastWriteTime);

	// We're done here.
	return 0;
}

/**
 * Get a file's size and time.
 * @param filename	[in] Filename (UTF-8)
 * @param pFileSize	[out] File size
 * @param pMtime	[out] Modification time (UNIX timestamp)
 * @return 0 on success; negative POSIX error code on error.
 */
int get_file_size_and_mtime(const char *filename, off64_t *pFileSize, rp_time_t *pMtime)
{
	return get_file_size_and_mtime_int(makeWinPath(filename), pFileSize, pMtime);
}

/**
 * Get a file's size and time.
 * @param filename	[in] Filename (UTF-16)
 * @param pFileSize	[out] File size
 * @param pMtime	[out] Modification time (UNIX timestamp)
 * @return 0 on success; negative POSIX error code on error.
 */
int get_file_size_and_mtime(const wchar_t *filename, off64_t *pFileSize, rp_time_t *pMtime)
{
	return get_file_size_and_mtime_int(makeWinPath(filename), pFileSize, pMtime);
}

} } // namespace LibRpFile::FileSystem
