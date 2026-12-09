/***************************************************************************
 * ROM Properties Page shell extension. (librpfile)                        *
 * FileSystem_posix.cpp: File system functions. (POSIX implementation)     *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "config.librpfile.h"
#include "FileSystem.hpp"

// Needed for realpath().
#define _BSD_SOURCE 1		// <=glibc-2.19
#define _DEFAULT_SOURCE 1	// >=glibc-2.20

// Common definitions, including function attributes.
#include "common.h"

// C includes
#include <fcntl.h>	// AT_FDCWD
#include <sys/stat.h>	// stat(), statx()
#include <utime.h>
#include <unistd.h>

// C includes (C++ namespace)
#include <cassert>
#include <cerrno>
#include <cstdlib>
#include <cstring>

// C++ STL classes
using std::string;

#ifndef O_DIRECTORY
#  warning O_DIRECTORY is not available on this system; rmkdir() may have a TOCTOU race condition.
#  define O_DIRECTORY 0
#endif /* !O_DIRECTORY */

// DT_* enumeration
#include "d_type.h"

namespace LibRpFile { namespace FileSystem {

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
	assert(!path.empty());
	if (unlikely(path.empty())) {
		return -EINVAL;
	}

	// If this is an absolute path, start at "/".
	// Otherwise, start at ".".
	const char *const basedir = likely(path[0] == RP_DIR_SEPARATOR) ? "/" : ".";
	int dfd = open(basedir, O_RDONLY | O_NOFOLLOW | O_DIRECTORY | O_CLOEXEC);
	if (dfd < 0) {
		// Error opening the root directory...
		return -errno;
	}

	// Check if the last character is a trailing slash.
	// strtok_r() ignores trailing delimiters.
	const bool hasTrailingSlash = (path.back() == RP_DIR_SEPARATOR);

	// Need to strdup() the string in order to use it with strtok_r().
	char *const path_dup = strdup(path.c_str());

	// Find all slashes and ensure the directory component exists.
	// NOTE: Ignoring the last directory component, since that should be a filename.
	char *saveptr = nullptr;
	const char *token = strtok_r(path_dup, RP_DIR_SEPARATOR_S, &saveptr);
	while (token) {
		// Get the next token in advance.
		const char *next_token = strtok_r(nullptr, RP_DIR_SEPARATOR_S, &saveptr);
		if (!next_token) {
			// No more tokens. This is the last path component.
			// NOTE: strtok_r() ignores trailing delimiters, so if
			// a trailing slash is present, we'll still process this
			// path component.
			if (!hasTrailingSlash) {
				break;
			}
		}

		// Empty components *should* be ignored, but we'll double-check anyway.
		if (token[0] == '\0') {
			token = next_token;
			continue;
		}

		// Attempt to create this subdirectory.
		bool mkdirIsEExist = false;
		if (mkdirat(dfd, token, mode) != 0) {
			// Could not create the subdirectory.
			// If it exists already, that's fine.
			// Otherwise, something went wrong.
			if (errno == EEXIST) {
				mkdirIsEExist = true;
			} else {
				// Something went wrong.
				close(dfd);
				free(path_dup);
				return -errno;
			}
		}

		// Open the subdirectory.
		// NOTE: Only using O_NOFOLLOW if mkdirat() succeeded.
		// If mkdirat() failed with EEXIST, then something's already there.
		const int openat_flags = (mkdirIsEExist)
			? (O_RDONLY | O_DIRECTORY | O_CLOEXEC)
			: (O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
		int subdfd = openat(dfd, token, openat_flags);
		if (subdfd < 0) {
			// Unable to open the subdirectory...
			int ret = -errno;
			close(dfd);
			free(path_dup);
			return ret;
		}

		// Close the previous directory and continue with the new subdirectory.
		close(dfd);
		dfd = subdfd;

		// Next token.
		token = next_token;
	}

	// rmkdir() succeeded.
	close(dfd);
	free(path_dup);
	return 0;
}

/**
 * Does a file exist?
 * @param pathname Pathname (UTF-8)
 * @param mode Mode
 * @return 0 if the file exists with the specified mode; non-zero if not.
 */
int access(const char *pathname, int mode)
{
	return ::access(pathname, mode);
}

/**
 * Get a file's size.
 * @param filename Filename (UTF-8)
 * @return Size on success; -1 on error.
 */
off64_t filesize(const char *filename)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return -1;
	}

#ifdef HAVE_STATX
	struct statx sbx;
	int ret = statx(AT_FDCWD, filename, 0, STATX_SIZE, &sbx);
	if (ret != 0 || !(sbx.stx_mask & STATX_SIZE)) {
		// statx() failed and/or did not return the file size.
		int ret = -errno;
		return (ret != 0 ? ret : -EIO);
	}
	return sbx.stx_size;
#else /* !HAVE_STATX */
	struct stat sb;
	if (stat(filename, &sb) != 0) {
		// stat() failed.
		int ret = -errno;
		return (ret != 0 ? ret : -EIO);
	}
	return sb.st_size;
#endif /* HAVE_STATX */
}

/**
 * Get the modification timestamp of a file.
 * @param filename	[in] Filename (UTF-8)
 * @param pMtime	[out] Buffer for the modification time (UNIX timestamp)
 * @return 0 on success; negative POSIX error code on error.
 */
int get_mtime(const char *filename, rp_time_t *pMtime)
{
	assert(filename && filename[0] != '\0');
	assert(pMtime != nullptr);
	if (!filename || filename[0] == '\0' || !pMtime) {
		return -EINVAL;
	}

#ifdef HAVE_STATX
	struct statx sbx;
	int ret = statx(AT_FDCWD, filename, 0, STATX_MTIME, &sbx);
	if (ret != 0 || !(sbx.stx_mask & STATX_MTIME)) {
		// statx() failed and/or did not return the modification time.
		int ret = -errno;
		return (ret != 0 ? ret : -EIO);
	}
	*pMtime = sbx.stx_mtime.tv_sec;
#else /* !HAVE_STATX */
	struct stat sb;
	if (stat(filename, &sb) != 0) {
		// stat() failed.
		int ret = -errno;
		return (ret != 0 ? ret : -EIO);
	}

	// NOTE: Not going to write a custom 64-bit wrapper for stat().
	// Support for 64-bit time_t on i386/armhf was added in:
	// - Linux kernel 5.1 (2019/05/05)
	// - glibc-2.34 (2021/08/01)
	*pMtime = sb.st_mtime;
#endif /* HAVE_STATX */

	return 0;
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

	int ret = unlink(filename);
	if (ret != 0) {
		// Error deleting the file.
		ret = -errno;
	}

	return ret;
}

/**
 * Get a file's d_type.
 * @param filename Filename
 * @param no_deref If true, don't resolve symlinks (i.e. lstat)
 * @return File d_type
 */
uint8_t get_file_d_type(const char *filename, bool no_deref)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return DT_UNKNOWN;
	}

	unsigned int mode;

#ifdef HAVE_STATX
	struct statx sbx;
	const int flags = (no_deref) ? AT_SYMLINK_NOFOLLOW : 0;
	int ret = statx(AT_FDCWD, filename, flags, STATX_TYPE, &sbx);
	if (ret != 0 || !(sbx.stx_mask & STATX_TYPE)) {
		// statx() failed and/or did not return the file type.
		return DT_UNKNOWN;
	}
	mode = sbx.stx_mode;
#else /* !HAVE_STATX */
	struct stat sb;
	int ret;
	if (no_deref) {
		ret = lstat(filename, &sb);
	} else {
		ret = stat(filename, &sb);
	}
	if (ret != 0) {
		// [l]stat() failed.
		return DT_UNKNOWN;
	}
	mode = sb.st_mode;
#endif /* HAVE_STATX */

	// The type bits in struct stat's mode match the
	// DT_* enumeration values.
	return IFTODT(mode);
}

/**
 * Get a file's d_type.
 * @param dfd Directory fd
 * @param filename Filename, relative to dfd (UTF-8)
 * @param no_deref If true, don't resolve symlinks (i.e. lstat)
 * @return d_type
 */
uint8_t get_file_d_type(int dfd, const char *filename, bool no_deref)
{
	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return DT_UNKNOWN;
	}

	unsigned int mode;
	const int flags = (no_deref) ? AT_SYMLINK_NOFOLLOW : 0;

#ifdef HAVE_STATX
	struct statx sbx;
	int ret = statx(dfd, filename, flags, STATX_TYPE, &sbx);
	if (ret != 0 || !(sbx.stx_mask & STATX_TYPE)) {
		// statx() failed and/or did not return the file type.
		return DT_UNKNOWN;
	}
	mode = sbx.stx_mode;
#else /* !HAVE_STATX */
	struct stat sb;
	int ret = fstatat(dfd, filename, &sb, flags);
	if (ret != 0) {
		// fstatat() failed.
		return DT_UNKNOWN;
	}
	mode = sb.st_mode;
#endif /* HAVE_STATX */

	// The type bits in struct stat's mode match the
	// DT_* enumeration values.
	return IFTODT(mode);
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
	return (get_file_d_type(filename, true) == DT_LNK);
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
	string s_ret;

	assert(filename != nullptr);
	assert(filename[0] != '\0');
	if (unlikely(!filename || filename[0] == '\0')) {
		return s_ret;
	}

	// NOTE: realpath() might not be available on some systems...
	char *const resolved_path = realpath(filename, nullptr);
	if (resolved_path != nullptr) {
		s_ret.assign(resolved_path);
		free(resolved_path);
	}
	return s_ret;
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
	return (get_file_d_type(filename, false) == DT_DIR);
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
	assert(filename && filename[0] != '\0');
	assert(pFileSize != nullptr);
	assert(pMtime != nullptr);
	if (unlikely(!filename || filename[0] == '\0' || !pFileSize || !pMtime)) {
		return -EINVAL;
	}

#ifdef HAVE_STATX
	struct statx sbx;
	int ret = statx(AT_FDCWD, filename, 0, STATX_TYPE | STATX_MTIME | STATX_SIZE, &sbx);
	if (ret != 0 || (sbx.stx_mask & (STATX_MTIME | STATX_SIZE)) != (STATX_MTIME | STATX_SIZE)) {
		// statx() failed and/or did not return the modification time or file size.
		int ret = -errno;
		return (ret != 0 ? ret : -EIO);
	}

	// Make sure this is not a directory.
	if ((sbx.stx_mask & STATX_TYPE) && S_ISDIR(sbx.stx_mode)) {
		// It's a directory.
		return -EISDIR;
	}

	// Return the file size and mtime.
	*pFileSize = sbx.stx_size;
	*pMtime = sbx.stx_mtime.tv_sec;
#else /* !HAVE_STATX */
	struct stat sb;
	if (stat(filename, &sb) != 0) {
		// stat() failed.
		int ret = -errno;
		return (ret != 0 ? ret : -EIO);
	}

	// Make sure this is not a directory.
	if (S_ISDIR(sb.st_mode)) {
		// It's a directory.
		return -EISDIR;
	}

	// Return the file size and mtime.
	*pFileSize = sb.st_size;

	// NOTE: Not going to write a custom 64-bit wrapper for stat().
	// Support for 64-bit time_t on i386/armhf was added in:
	// - Linux kernel 5.1 (2019/05/05)
	// - glibc-2.34 (2021/08/01)
	*pMtime = sb.st_mtime;
#endif /* HAVE_STATX */

	return 0;
}

} } // namespace LibRpFile::FileSystem
