/***************************************************************************
 * ROM Properties Page shell extension. (librptext)                        *
 * conversion_iconv.cpp: Text encoding functions (iconv version)           *
 *                                                                         *
 * Copyright (c) 2009-2027 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "config.librptext.h"
#include "config.libc.h"
#include "conversion.hpp"
#include "NULL-check.hpp"

#if defined(_WIN32)
#  error conversion_iconv.cpp is not supported on Windows.
#elif !defined(HAVE_ICONV)
#  error conversion_iconv.cpp requires the iconv() function.
#endif

// Determine the system encodings.
#include "librpbyteswap/byteorder.h"
#if SYS_BYTEORDER == SYS_BIG_ENDIAN
static const char RP_ICONV_UTF16_ENCODING[] = "UTF-16BE";
#else
static const char RP_ICONV_UTF16_ENCODING[] = "UTF-16LE";
#endif

// iconv
#if (defined(__FreeBSD__) || defined(__DragonFly__)) && !defined(HAVE_ICONV_LIBICONV)
// FreeBSD 10.0 has its own iconv() implementation, but if
// GNU libiconv is installed (/usr/local), its header gets
// used first, so explicitly use the system iconv.h on
// non-Linux systems.
#  include </usr/include/iconv.h>
#else
// iconv() is either in libiconv only, or this is Linux.
// Use iconv.h normally.
#  include <iconv.h>
#endif

// C includes (C++ namespace)
#include <cassert>

// for __GLIBC__
#ifdef HAVE_FEATURES_H
#  include <features.h>
#endif /* HAVE_FEATURES_H */

// C++ STL classes
#include <algorithm>
#include <vector>
using std::string;
using std::u16string;
using std::vector;

// libfmt
#include "rp-libfmt.h"

namespace LibRpText {

/** OS-specific text conversion functions. **/

/**
 * Convert a string from one character set to another.
 * @tparam T		[in] char or char16_t, depending on string type
 * @param src 		[in] Source string
 * @param len           [in] Source length, in bytes
 * @param src_charset	[in] Source character set
 * @param dest_charset	[in] Destination character set
 * @param ignoreErr	[in] If true, ignore errors. ("//IGNORE" on glibc/libiconv)
 * @return Converted string, or nullptr on error.
 */
template<typename T>
static std::basic_string<T> T_rp_iconv(
	const char *src, int len,
	const char *src_charset, const char *dest_charset,
	bool ignoreErr = false)
{
	std::basic_string<T> s_ret;
#ifdef RP_WIS16
	static_assert(sizeof(wchar_t) == sizeof(char16_t), "RP_WIS16 is defined, but wchar_t is not 16-bit!");
#else /* !RP_WIS16 */
	static_assert(sizeof(wchar_t) != sizeof(char16_t), "RP_WIS16 is not defined, but wchar_t is 16-bit!");
#endif /* RP_WIS16 */

	assert(src != nullptr);
	//assert(len > 0);	// Don't assert on empty strings.
	assert(src_charset != nullptr);
	assert(dest_charset != nullptr);
	if (!src || len <= 0 || !src_charset || !dest_charset) {
		return s_ret;
	}

	// Based on examples from:
	// * http://www.delorie.com/gnu/docs/glibc/libc_101.html
	// * http://www.codase.com/search/call?name=iconv

	// Open an iconv descriptor.
	iconv_t cd;
#if defined(__GLIBC__) || defined(HAVE_ICONV_LIBICONV)
	// glibc/libiconv: Append "//IGNORE" to the source character set
	// if ignoreErr == true.
	// TODO: Destination, not source?
	if (ignoreErr) {
		char tmpsrc[32];
		auto result = fmt::format_to_n(tmpsrc, sizeof(tmpsrc)-1, FSTR("{:s}//IGNORE"), src_charset);
		*(result.out) = '\0';
		cd = iconv_open(dest_charset, tmpsrc);
	} else {
		// Not ignoring errors.
		cd = iconv_open(dest_charset, src_charset);
	}
#else
	cd = iconv_open(dest_charset, src_charset);
#endif

	if (!cd || cd == (iconv_t)(-1)) {
		// Error opening iconv.
		return s_ret;
	}

	// Allocate the output buffer.
	// UTF-8 is variable length, and the largest UTF-8 character is 4 bytes long.
	// Start with 64 bytes in the output buffer, and add 64 whenever we run out of space.
	// FIXME: Or 128, or 64*sizeof(T)?
#define OUT_BLOCK_SIZE 64U
	size_t src_bytes_len = (size_t)len;
	size_t out_bytes_len = (src_bytes_len * 4) + 4;
	if (out_bytes_len > OUT_BLOCK_SIZE) {
		out_bytes_len = OUT_BLOCK_SIZE;
	}
	size_t out_bytes_remaining = out_bytes_len;
	s_ret.resize(out_bytes_remaining / sizeof(T));

	// Total output bytes used
	size_t total_out_bytes = 0;

	// Input and output pointers
	char *inptr = const_cast<char*>(src);			// Input pointer
	char *outptr = reinterpret_cast<char*>(&s_ret[0]);	// Output pointer

#ifdef __FreeBSD__
	// Flags for FreeBSD's __iconv().
	const uint32_t iconv_flags = (ignoreErr ? __ICONV_F_HIDE_INVALID : 0);
#endif /* __FreeBSD */

	bool success = true;
	while (success && src_bytes_len > 0) {
		size_t size = 0;

#ifdef __FreeBSD__
		// Use FreeBSD's __iconv() to ignore errors if specified.
		size = __iconv(cd, &inptr, &src_bytes_len, &outptr, &out_bytes_remaining, iconv_flags, nullptr);
#else /* !__FreeBSD__ */
		size = iconv(cd, &inptr, &src_bytes_len, &outptr, &out_bytes_remaining);
#endif

		if (size == static_cast<size_t>(-1)) {
			// Check the error code.
			switch (errno) {
				case EINVAL: {
					// Incomplete multibyte sequence at the end of the chunk.
					// This is probably an invalid byte sequence.
					success = false;
#if 0
					// FIXME: If this was chunked, it could be an incomplete
					// multibyte sequence, but that shouldn't happen, since
					// we're using the full string as the input data...
					const size_t in_bytes_processed = len - src_bytes_len;
					src += in_bytes_processed;
					src_bytes_len -= in_bytes_processed;
					len = in_bytes_processed;
#endif
					break;
				}

				case E2BIG:
					// Out of space in the output buffer.
					// We'll expand it after the break.
					break;

				case EILSEQ:
				default:
					// Invalid byte sequence.
					// FIXME: Flag to indicate that we want to have
					// a partial Shift-JIS conversion?
					// Madou Monogatari I (MD) has a broken Shift-JIS
					// code point, which breaks conversion.
					// (Reported by andlabs.)
					success = false;
					break;
			}
		}

		if (!success) {
			break;
		}

		if (out_bytes_remaining < 4 && src_bytes_len > 0) {
			// Expand the output buffer.
			const size_t out_bytes_processed = out_bytes_len - out_bytes_remaining;
			total_out_bytes += out_bytes_processed;
			assert((total_out_bytes % sizeof(T)) == 0);
			if ((total_out_bytes % sizeof(T)) != 0) {
				// Unaligned somehow...
				iconv_close(cd);
				s_ret.clear();
				s_ret.shrink_to_fit();
				return s_ret;
			}

			s_ret.resize((total_out_bytes + out_bytes_len) / sizeof(T));
			outptr = reinterpret_cast<char*>(&s_ret[total_out_bytes / sizeof(T)]);
			out_bytes_remaining = out_bytes_len;
		}
	}

	if (!success) {
		// The string was not converted successfully.
		iconv_close(cd);
		s_ret.clear();
		s_ret.shrink_to_fit();
		return s_ret;
	}

	// Add the last bytes processed.
	const size_t out_bytes_processed = out_bytes_len - out_bytes_remaining;
	total_out_bytes += out_bytes_processed;

	// Flush any remaining shift sequences, if any.
	size_t size = iconv(cd, nullptr, nullptr, &outptr, &out_bytes_remaining);
	if (size > 0 && size != static_cast<size_t>(-1)) {
		total_out_bytes += size;
	}

	// Close the iconv descriptor.
	iconv_close(cd);

	// The string was converted successfully.
	assert((out_bytes_remaining % sizeof(T)) == 0);
	assert((out_bytes_remaining / sizeof(T)) < s_ret.size());
	if ((out_bytes_remaining / sizeof(T)) < s_ret.size()) {
		s_ret.resize(s_ret.size() - (out_bytes_remaining / sizeof(T)));
	}

	// Return the output buffer.
	s_ret.shrink_to_fit();
	return s_ret;
}

/** Generic code page functions **/

/**
 * Convert a code page to an encoding name.
 * @param enc_name	[out] Buffer for encoding name.
 * @param len		[in] Length of enc_name.
 * @param cp		[in] Code page number.
 */
static string codePageToEncName(unsigned int cp)
{
	string str;

	// Check for "special" code pages.
	switch (cp) {
		case CP_ACP:
			// TODO: Get the system code page.
			// Assuming cp1252 for now.
			str.assign("CP1252");
			break;

		case CP_LATIN1:
			str.assign("LATIN1");
			break;

		case CP_UTF8:
			str.assign("UTF-8");
			break;

		default: {
			fmt::format_to(std::back_inserter(str), FSTR("CP{:d}"), cp);
			break;
		}
	}

	return str;
}

/**
 * Convert 8-bit text to UTF-8 or UTF-16.
 * Trailing NULL bytes will be removed.
 *
 * The specified code page number will be used.
 *
 * @tparam T char (UTF-8) or char16_t (UTF-16)
 * @param out_encoding [in] Output encoding
 * @param cp	[in] Code page number
 * @param str	[in] 8-bit text
 * @param len	[in] Length of str, in bytes (-1 for NULL-terminated string)
 * @param flags	[in] Flags (See TextConv_Flags_e)
 * @return UTF-8 string
 */
template<typename T>
static std::basic_string<T> T_cpN_to_unicode(const char *out_encoding, unsigned int cp, const char *str, int len, unsigned int flags)
{
	std::basic_string<T> s_ret;

	len = check_NULL_terminator(str, len);

	// Get the encoding name for the primary code page.
	const string cp_name = codePageToEncName(cp);

	// If we *want* to fall back to cp1252 on error,
	// then the first conversion should fail on errors.
	const bool ignoreErr = !(flags & TEXTCONV_FLAG_CP1252_FALLBACK);

	// Attempt to convert the text to UTF-8.
	// NOTE: "//IGNORE" sometimes doesn't work, so we won't
	// check for TEXTCONV_FLAG_CP1252_FALLBACK here.

	if ((flags & TEXTCONV_FLAG_JIS_X_0208) && len >= 1) {
		// Check if the string might be JIS X 0208.
		// If it is, make it EUC-JP compatible, then convert it.
		bool is0208 = false;
		// Heuristic: First character should be 0x21-0x24.
		if (*str >= 0x21 && *str <= 0x24) {
			is0208 = true;
			const char *const p_end = str + len;
			for (const char *p = str + 1; p < p_end; p++) {
				const uint8_t chr = static_cast<uint8_t>(*p);
				if (chr == 0) {
					// End of string
					break;
				} else if (chr & 0x80) {
					// High bit cannot be set
					is0208 = false;
					break;
				}
			}
		}

		if (is0208) {
			// Make the string EUC-JP compatible.
			string eucJP(str, len);
			std::transform(eucJP.begin(), eucJP.end(), eucJP.begin(),
				[](char c) noexcept -> char {
					return c | 0x80;
				});
			s_ret = T_rp_iconv<T>(eucJP.data(), eucJP.size(), "EUC-JP", out_encoding, ignoreErr);
		}
	}

	if (s_ret.empty()) {
		// Standard string conversion
		s_ret = T_rp_iconv<T>(str, len*sizeof(*str), cp_name.c_str(), out_encoding, ignoreErr);
	}

	if (s_ret.empty() && (flags & TEXTCONV_FLAG_CP1252_FALLBACK)) {
		// Try cp1252 fallback.
		// NOTE: Sometimes cp1252 fails, even with ignore set.
		if (cp != 1252) {
			s_ret = T_rp_iconv<T>(str, len*sizeof(*str), "CP1252", out_encoding, true);
		}
		if (s_ret.empty()) {
			// Try Latin-1 fallback.
			if (cp != CP_LATIN1) {
				s_ret = T_rp_iconv<T>(str, len*sizeof(*str), "LATIN1", out_encoding, true);
			}
		}
	}

#if !defined(__GLIBC__) || defined(HAVE_ICONV_LIBICONV)
	if (!s_ret.empty() && cp == CP_SJIS) {
		// Some versions of libiconv map characters differently compared to cp932:
		// - FreeBSD Shift-JIS: 8160: mapped to U+301C (WAVE DASH); cp932 uses U+FF5E (FULLWIDTH TILDE)
		// - Termux libiconv: 817C: mapped to U+2212 (MINUS SIGN); cp932 uses U+FF0D (FULLWIDTH HYPHEN-MINUS)
		// FIXME: musl libc's cp932 is lacking and can't really be fixed here...
		if_constexpr (sizeof(T) == sizeof(uint8_t)) {
			const auto s_ret_end = s_ret.end();
			for (auto p = s_ret.begin(); p != s_ret_end; ++p) {
				if ((uint8_t)p[0] == 0xE3 && (uint8_t)p[1] == 0x80 && (uint8_t)p[2] == 0x9C) {
					// Found U+301C: WAVE DASH
					// Convert to U+FF5E: FULLWIDTH TILDE
					p[0] = (uint8_t)0xEF;
					p[1] = (uint8_t)0xBD;
					p[2] = (uint8_t)0x9E;
					p += 2;
				} else if ((uint8_t)p[0] == 0xE2 && (uint8_t)p[1] == 0x88 && (uint8_t)p[2] == 0x92) {
					// Found U+2212: MINUS SIGN
					// Convert to U+FF0D: FULLWIDTH HYPHEN-MINUS
					p[0] = (uint8_t)0xEF;
					p[1] = (uint8_t)0xBC;
					p[2] = (uint8_t)0x8D;
					p += 2;
				}
			}
		} else if_constexpr (sizeof(T) == sizeof(uint16_t)) {
			const auto s_ret_end = s_ret.end();
			for (auto p = s_ret.begin(); p != s_ret_end; ++p) {
				const uint16_t chr = static_cast<uint16_t>(*p);
				if (chr == 0x301C) {
					// Found U+301C: WAVE DASH
					// Convert to U+FF5E: FULLWIDTH TILDE
					*p = 0xFF5E;
				} else if (chr == 0x2212) {
					// Found U+2212: MINUS SIGN
					// Convert to U+FF0D: FULLWIDTH HYPHEN-MINUS
					*p = 0xFF0D;
				}
			}
		} else {
			static_assert(sizeof(T) == sizeof(uint8_t) || sizeof(T) == sizeof(uint16_t), "Wrong character size!");
		}
	}
#endif /* !__GLIBC__ || HAVE_ICONV_LIBICONV */

	return s_ret;
}

/**
 * Convert 8-bit text to UTF-8.
 * Trailing NULL bytes will be removed.
 *
 * The specified code page number will be used.
 *
 * @param cp	[in] Code page number
 * @param str	[in] 8-bit text
 * @param len	[in] Length of str, in bytes (-1 for NULL-terminated string)
 * @param flags	[in] Flags. (See TextConv_Flags_e)
 * @return UTF-8 string
 */
string cpN_to_utf8(unsigned int cp, const char *str, int len, unsigned int flags)
{
	string s_ret;

	if (cp & static_cast<unsigned int>(CpRp::Base)) {
		// RP-custom code page.
		s_ret = cpRP_to_utf8(static_cast<CpRp>(cp), str, len);
	} else {
		// Regular code page.
		s_ret = T_cpN_to_unicode<char>("UTF-8", cp, str, len, flags);
	}

	return s_ret;
}

/**
 * Convert 8-bit text to UTF-16.
 * Trailing NULL bytes will be removed.
 *
 * The specified code page number will be used.
 *
 * @param cp	[in] Code page number
 * @param str	[in] 8-bit text
 * @param len	[in] Length of str, in bytes (-1 for NULL-terminated string)
 * @param flags	[in] Flags (See TextConv_Flags_e)
 * @return UTF-16 string
 */
u16string cpN_to_utf16(unsigned int cp, const char *str, int len, unsigned int flags)
{
	return T_cpN_to_unicode<char16_t>(RP_ICONV_UTF16_ENCODING, cp, str, len, flags);
}

/**
 * Convert UTF-8 to 8-bit text.
 * Trailing NULL bytes will be removed.
 *
 * The specified code page number will be used.
 * Invalid characters will be ignored.
 *
 * @param cp	[in] Code page number.
 * @param str	[in] UTF-8 text.
 * @param len	[in] Length of str, in bytes. (-1 for NULL-terminated string)
 * @return 8-bit text.
 */
string utf8_to_cpN(unsigned int cp, const char *str, int len)
{
	len = check_NULL_terminator(str, len);

	// Get the encoding name for the primary code page.
	const string cp_name = codePageToEncName(cp);

	// Attempt to convert the text from UTF-8.
	return T_rp_iconv<char>(str, len*sizeof(*str), "UTF-8", cp_name.c_str(), true);
}

/**
 * Convert UTF-16 to 8-bit text.
 * Trailing NULL bytes will be removed.
 *
 * The specified code page number will be used.
 * Invalid characters will be ignored.
 *
 * @param cp	[in] Code page number.
 * @param wcs	[in] UTF-16 text.
 * @param len	[in] Length of str, in bytes. (-1 for NULL-terminated string)
 * @return 8-bit text.
 */
string utf16_to_cpN(unsigned int cp, const char16_t *wcs, int len)
{
	len = check_NULL_terminator(wcs, len);

	// Get the encoding name for the primary code page.
	const string cp_name = codePageToEncName(cp);

	// Ignore errors if converting to anything other than UTF-8.
	const bool ignoreErr = (cp != CP_UTF8);

	// Attempt to convert the text from UTF-8.
	return T_rp_iconv<char>(reinterpret_cast<const char*>(wcs), len*sizeof(*wcs), RP_ICONV_UTF16_ENCODING, cp_name.c_str(), ignoreErr);
}

/** Specialized UTF-16 conversion functions. **/

/**
 * Convert 16-bit Unicode text to UTF-8.
 * Trailing NULL bytes will be removed.
 * [INTERNAL VERSION, called by utf16(le|be)_to_utf8().]
 * @param src_encoding [in] Source encoding
 * @param wcs	[in] 16-bit Unicode text
 * @param len	[in] Length of wcs, in characters (-1 for NULL-terminated string)
 * @return UTF-8 string
 */
static string INT_utf16_to_utf8(const char *src_encoding, const char16_t *wcs, int len)
{
	len = check_NULL_terminator(wcs, len);

	// Attempt to convert the text from UTF-16LE to UTF-8.
	return T_rp_iconv<char>(reinterpret_cast<const char*>(wcs), len*sizeof(*wcs), src_encoding, "UTF-8");
}

/**
 * Convert UTF-16LE text to UTF-8.
 * Trailing NULL bytes will be removed.
 * @param wcs	[in] UTF-16LE text
 * @param len	[in] Length of wcs, in characters (-1 for NULL-terminated string)
 * @return UTF-8 string
 */
string utf16le_to_utf8(const char16_t *wcs, int len)
{
	return INT_utf16_to_utf8("UTF-16LE", wcs, len);
}

/**
 * Convert UTF-16BE text to UTF-8.
 * Trailing NULL bytes will be removed.
 * @param wcs	[in] UTF-16BE text
 * @param len	[in] Length of wcs, in characters (-1 for NULL-terminated string)
 * @return UTF-8 string
 */
string utf16be_to_utf8(const char16_t *wcs, int len)
{
	return INT_utf16_to_utf8("UTF-16BE", wcs, len);
}

/**
 * Convert UTF-16 text to cp1252.
 * Trailing NULL bytes will be removed.
 *
 * NOTE: On non-Windows systems, iconv() does *not* handle "invalid" cp1252 characters.
 * This function preprocesses the string in order to process those characters.
 * This is needed in order to handle Xbox 360 "mojibake" encoding.
 *
 * @param wcs	[in] UTF-16 text
 * @param len	[in] Length of str, in bytes (-1 for NULL-terminated string)
 * @return cp1252 string.
 */
std::string utf16_to_cp1252(const char16_t *wcs, int len)
{
	string s_ret;
	len = check_NULL_terminator(wcs, len);

	// Find any "invalid" cp1252 characters.
	// Character indexes in wcs are stored, which should map directly
	// to character indexes in the resulting string.
	// FIXME: This may break if non-BMP characters are present.
	vector<int> char_idx;

	for (int i = 0; i < len; i++) {
		switch (wcs[i]) {
			default:
				break;

			case 0x0081:
			case 0x008D:
			case 0x008F:
			case 0x0090:
			case 0x009D:
				// Invalid cp1252 character.
				char_idx.push_back(i);
				break;
		}
	}

	if (char_idx.empty()) {
		// No invalid characters. Convert it directly.
		// NOTE: Assigning to `s_ret` for named-return-value optimization.
		s_ret = T_rp_iconv<char>(reinterpret_cast<const char*>(wcs), len*sizeof(*wcs), RP_ICONV_UTF16_ENCODING, "CP1252", false);
		return s_ret;
	}

	// Convert using "//TRANSLIT", then manually replace the bad characters.
	s_ret = T_rp_iconv<char>(reinterpret_cast<const char*>(wcs), len*sizeof(*wcs), RP_ICONV_UTF16_ENCODING, "CP1252//TRANSLIT", false);
	if (s_ret.empty()) {
		// Conversion failed...
		return s_ret;
	}

	const int s_ret_size = static_cast<int>(s_ret.size());
	for (int idx : char_idx) {
		assert(idx < s_ret_size);
		if (idx >= s_ret_size) {
			// Invalid index?
			s_ret.clear();
			return s_ret;
		}
		s_ret[idx] = static_cast<char>(static_cast<uint8_t>(wcs[idx]));
	}

	return s_ret;
}

}
