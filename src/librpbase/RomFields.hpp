/***************************************************************************
 * ROM Properties Page shell extension. (librpbase)                        *
 * RomFields.hpp: ROM fields class.                                        *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#pragma once

#include "common.h"
#include "dll-macros.h"	// for RP_LIBROMDATA_PUBLIC
#include "time_r.h"	// for rp_time_t

// C includes (C++ namespace)
#include <cstddef>	/* size_t */
#include <cstdint>
#include <cstring>
#include <ctime>

// C++ includes
#include <array>
#include <map>
#include <string>
#include <vector>
#include "rp-string_view.hpp"

// Other rom-properties libraries
#include "librptexture/img/rp_image.hpp"

namespace LibRpBase {

// Text alignment macros
#define TXA_D	(LibRpBase::RomFields::TextAlign::TXA_DEFAULT)
#define TXA_L	(LibRpBase::RomFields::TextAlign::TXA_LEFT)
#define TXA_C	(LibRpBase::RomFields::TextAlign::TXA_CENTER)
#define TXA_R	(LibRpBase::RomFields::TextAlign::TXA_RIGHT)

// Column sizing macros
// Based on Qt5's QHeaderView::ResizeMode.
#define COLSZ_I	(LibRpBase::RomFields::ColSizing::COLSZ_INTERACTIVE)
//#define COLSZ_F	(LibRpBase::RomFields::ColSizing::COLSZ_FIXED)
#define COLSZ_S	(LibRpBase::RomFields::ColSizing::COLSZ_STRETCH)
#define COLSZ_R	(LibRpBase::RomFields::ColSizing::COLSZ_RESIZETOCONTENTS)

// Column sorting macros
#define COLSORT_STD	(LibRpBase::RomFields::ColSorting::COLSORT_STANDARD)
#define COLSORT_NC	(LibRpBase::RomFields::ColSorting::COLSORT_NOCASE)
#define COLSORT_NUM	(LibRpBase::RomFields::ColSorting::COLSORT_NUMERIC)

// Text format macros
#define COLTEXTFMT_DEFAULT	(LibRpBase::RomFields::ColTextFormat::COLTEXTFORMAT_DEFAULT)
#define COLTEXTFMT_ACHIEVEMENT	(LibRpBase::RomFields::ColTextFormat::COLTEXTFORMAT_ACHIEVEMENT)

// RFT_LISTDATA macros for both text alignment and column sizing.
// - # indicates number of columns.
// - Parameters are for columns 0, 1, 2, 3, etc.
// - This does NOT include checkboxes or icons.
#define AFLD_ALIGN1(a)				((a)&3U)
#define AFLD_ALIGN2(a,b)			(AFLD_ALIGN1(a)|(((b)&3U)<<2U))
#define AFLD_ALIGN3(a,b,c)			(AFLD_ALIGN2(a,b)|(((c)&3U)<<4U))
#define AFLD_ALIGN4(a,b,c,d)			(AFLD_ALIGN3(a,b,c)|(((d)&3U)<<6U))
#define AFLD_ALIGN5(a,b,c,d,e)			(AFLD_ALIGN4(a,b,c,d)|(((e)&3U)<<8U))
#define AFLD_ALIGN6(a,b,c,d,e,f)		(AFLD_ALIGN5(a,b,c,d,e)|(((f)&3U)<<10U))
#define AFLD_ALIGN7(a,b,c,d,e,f,g)		(AFLD_ALIGN6(a,b,c,d,e,f)|(((g)&3U)<<12U))
#define AFLD_ALIGN8(a,b,c,d,e,f,g,h)		(AFLD_ALIGN7(a,b,c,d,e,f,g)|(((h)&3U)<<14U))

class RP_LIBROMDATA_PUBLIC RomFields
{
public:
	// ROM field types
	enum class RomFieldType : uint8_t {
		RFT_INVALID,		// Invalid. (skips the field)
		RFT_STRING,		// Basic string.
		RFT_BITFIELD,		// Bitfield.
		RFT_LISTDATA,		// ListData.
		RFT_DATETIME,		// Date/Time.
		RFT_AGE_RATINGS,	// Age ratings.
		RFT_DIMENSIONS,		// Image dimensions.
		RFT_STRING_MULTI,	// Multi-language string.
	};

	// String format flags (RFT_STRING)
	enum ATTR_FLAG_ENUM StringFormat : unsigned int {
		// Print the string using a monospaced font.
		STRF_MONOSPACE	= (1U << 0),

		// Print the string using a "warning" font.
		// (usually bold and red)
		STRF_WARNING	= (1U << 1),

		// "Credits" field.
		// Used for providing credits for an external database.
		// Highlighting is disabled.
		// To enable links, add STRF_PARSE_LINKS.
		// This field is also always shown at the bottom of the
		// dialog and with center-aligned text.
		// NOTE: Maximum of one STRF_CREDITS per RomData subclass.
		STRF_CREDITS	= (1U << 2),

		// Trim spaces from the end of strings.
		STRF_TRIM_END	= (1U << 3),

		// Numeric formatting: Use lowercase letters for hexadecimal.
		STRF_HEX_LOWER	= (1U << 4),

		// Hexdump: No spaces.
		STRF_HEXDUMP_NO_SPACES	= (1U << 5),

		// Parse links. This uses a subset of HTML:
		// - Links must use the exact format: `<a href="https://blahblahblah">description</a>`
		// - Standard HTML entity rules apply, e.g. `&lt;`, `&gt`;, and `&amp;`.
		// - HTML tags other than `<a>` will be displayed as plaintext.
		STRF_PARSE_LINKS	= (1U << 6),

		// Use the Nintendo Rodin NTLG font if available.
		// Use for strings that might include characters in the
		// U+E000 Private Use Area, e.g. Nintendo GameCube, Wii, Wii U,
		// DS, DSi, and 3DS button symbols.
		STRF_NTLG_FONT		= (1U << 7),
	};

	// Display flags for RFT_LISTDATA
	enum ATTR_FLAG_ENUM ListDataFlags : unsigned int {
		// Show the ListView on a separate row
		// from the description label.
		RFT_LISTDATA_SEPARATE_ROW = (1U << 0),

		// Enable checkboxes.
		// NOTE: Mutually exclusive with icons.
		RFT_LISTDATA_CHECKBOXES = (1U << 1),

		// Enable icons.
		// NOTE: Mutually exclusive with checkboxes.
		RFT_LISTDATA_ICONS	= (1U << 2),

		// String data is multi-lingual.
		// NOTE: This changes the structure of the
		// data field!
		RFT_LISTDATA_MULTI	= (1U << 3),
	};

	// Display flags for RFT_DATETIME
	enum ATTR_FLAG_ENUM DateTimeFlags : uint8_t {
		// Default formatting
		RFT_DATETIME_DEFAULT = 0U,

		// Show the date value
		RFT_DATETIME_HAS_DATE = (1U << 0),

		// Show the time value
		RFT_DATETIME_HAS_TIME = (1U << 1),

		// Date does not have a valid year value
		RFT_DATETIME_NO_YEAR = (1U << 2),

		// Mask for date/time display values
		RFT_DATETIME_HAS_DATETIME_MASK = RFT_DATETIME_HAS_DATE | RFT_DATETIME_HAS_TIME,
		RFT_DATETIME_HAS_DATETIME_NO_YEAR_MASK = RFT_DATETIME_HAS_DATE | RFT_DATETIME_HAS_TIME | RFT_DATETIME_NO_YEAR,

		// Show the timestamp as UTC instead of the local timezone.
		// This is useful for timestamps that aren't actually
		// adjusted for the local timezone.
		RFT_DATETIME_IS_UTC = (1U << 3),
	};

	// Age Ratings indexes
	// These directly correspond to Wii and/or 3DS fields.
	enum class AgeRatingsCountry : int8_t {
		Invalid		= -1,

		Japan		= 0,	// Japan (CERO)
		USA		= 1,	// USA (ESRB)
		Unused		= 2,	// Unused (may have been England/BBFC before PEGI?)
		Germany		= 3,	// Germany (USK)
		Europe		= 4,	// Europe (PEGI)
		Finland		= 5,	// Finland (MEKU)
		Portugal	= 6,	// Portugal (PEGI-PT)
		England		= 7,	// England (BBFC)
		Australia	= 8,	// Australia (ACB/COB)
		SouthKorea	= 9,	// South Korea (GRB, formerly KMRB)
		Taiwan		= 10,	// Taiwan (CGSRR)
		NewZealand	= 11,	// New Zealand (OFLC)
		MaxAllocated,		// Maximum number of age rating fields allocated so far

		Max		= 16	// Maximum number of age rating fields
	};

	// Age Ratings bitfields
	enum AgeRatingsBitfield : uint16_t {
		AGEBF_MIN_AGE_MASK	= 0x001FU,	// Low 5 bits indicate the minimum age.
		AGEBF_ACTIVE		= 0x0020U,	// Rating is only valid if this is set.
		AGEBF_PENDING		= 0x0040U,	// Rating is pending.
		AGEBF_NO_RESTRICTION	= 0x0080U,	// No age restriction.
		AGEBF_ONLINE_PLAY	= 0x0100U,	// Rating may change due to online play.
		AGEBF_PROHIBITED	= 0x0200U,	// Game is specifically prohibited.
	};

	// Age Ratings type
	typedef std::array<uint16_t, (unsigned int)AgeRatingsCountry::Max> age_ratings_t;

	// Text alignment for RFT_LISTDATA
	enum TextAlign : uint32_t {
		TXA_DEFAULT	= 0U,	// OS default
		TXA_LEFT	= 1U,
		TXA_CENTER	= 2U,
		TXA_RIGHT	= 3U,

		TXA_BITS	= 2U,
		TXA_MASK	= 3U,
	};

	// Column sizing for RFT_LISTDATA
	// Based on Qt5's QHeaderView::ResizeMode.
	enum ColSizing : uint32_t {
		COLSZ_INTERACTIVE	= 0U,
		//COLSZ_FIXED		= 2U,
		COLSZ_STRETCH		= 1U,
		COLSZ_RESIZETOCONTENTS	= 3U,

		COLSZ_BITS		= 2U,
		COLSZ_MASK		= 3U,
	};

	// Column sorting for RFT_LISTDATA
	enum ColSorting : uint32_t {
		COLSORT_STANDARD	= 0U,	// Standard sort
		COLSORT_NOCASE		= 1U,	// Case-insensitive sort
		COLSORT_NUMERIC		= 2U,	// Numeric sort
		//COLSORT_3		= 3U,

		COLSORT_BITS		= 2U,
		COLSORT_MASK		= 3U,
	};

	// Column sort order
	// Maps to GtkSortType and Qt::SortOrder.
	enum ColSortOrder : uint8_t {
		COLSORTORDER_ASCENDING	= 0U,
		COLSORTORDER_DESCENDING	= 1U,
	};

	// Text formatting
	enum ColTextFormat : uint8_t {
		COLTEXTFORMAT_DEFAULT		= 0U,	// Default formatting
		COLTEXTFORMAT_ACHIEVEMENT	= 1U,	// Achievement-style formatting

		COLTEXTFORMAT_BITS		= 2U,
		COLTEXTFORMAT_MASK		= 3U,
	};

	// RFT_LISTDATA per-column attributes
	// Up to 8 columns can be specified using
	// two bits each, with the two LSBs indicating
	// column 0, next two bits column 1, etc.
	// See the TextAlign enum.
	struct ListDataColAttrs_t {
		uint16_t align_headers;	// Header alignment
		uint16_t align_data;	// Data alignment
		uint16_t sizing;	// Column sizing
		uint16_t sorting;	// Column sorting
		uint16_t text_format;	// Text formatting

		int8_t   sort_col;	// Default sort column (-1 for none)
		ColSortOrder sort_dir;	// Sort order

		// Timestamp column: String is 8 bytes and contains a 64-bit time_t.
		// If the string is not exactly 8 bytes, it will be handled as a regular string.
		uint8_t is_timestamp;	// Should a column be interpreted as a timestamp? (bitfield)
		DateTimeFlags dtflags;	// Date/Time flags (applies to all timestamp columns)

		/**
		 * Shift the column alignment/sizing/sorting bits by one column.
		 */
		void shiftRight(void)
		{
			align_headers >>= TXA_BITS;
			align_data >>= TXA_BITS;
			sizing >>= COLSZ_BITS;
			sorting >>= COLSORT_BITS;
			text_format >>= COLTEXTFORMAT_BITS;
		}
	};

	// Typedefs for various containers
	typedef std::map<uint32_t, std::string> StringMultiMap_t;
	typedef std::vector<std::vector<std::string> > ListData_t;
	typedef std::map<uint32_t, ListData_t> ListDataMultiMap_t;
	typedef std::vector<LibRpTexture::rp_image_const_ptr > ListDataIcons_t;

	// ROM field struct
	// Dynamically allocated
	struct Field {
		/**
		 * Initialize a RomFields::Field object.
		 * Defaults to zero init.
		 */
		Field()
			: name(nullptr)
			, type(RomFieldType::RFT_INVALID)
			, tabIdx(0)
			, flags(0)
		{
			// NOTE: desc/data are not zeroed here.
			// They must be set afterwards.
			// (Optimization; RomFields::Field should only be created by RomFields.)
		}

		/**
		 * Initialize a RomFields::Field object.
		 * Some values will be initialized here.
		 * desc and data must be set afterwards.
		 * @param name
		 * @param type
		 * @param tabIdx
		 * @param flags
		 */
		Field(const char *name, RomFieldType type, uint8_t tabIdx, unsigned int flags)
			: name(name ? strdup(name) : nullptr)
			, type(type)
			, tabIdx(tabIdx)
			, flags(flags)
		{
			// NOTE: desc/data are not zeroed here.
			// They must be set afterwards.
			// (Optimization; RomFields::Field should only be created by RomFields.)
		}

		/**
		 * Destructor
		 *
		 * NOTE: Exported for test case purposes.
		 */
		~Field();

		Field(const Field &other);			// copy constructor
		Field& operator=(Field other);			// assignment operator
		Field(Field &&other) noexcept;			// move constructor
		Field& operator=(Field &&other) noexcept;	// move assignment operator

		/** Fields **/

		const char *name;	// Field name
		RomFieldType type;	// ROM field type
		uint8_t tabIdx;		// Tab index (0 for default)
		unsigned int flags;	// Flags (type-specific)

		inline bool isValid(void) const
		{
			return (type != RomFieldType::RFT_INVALID);
		}

		// Field description
		union _desc {
			struct _bitfield {
				// Bit flag names
				// Must be a vector of at least 'elements' strings.
				// If a name is nullptr, that element is skipped.
				const std::vector<std::string> *names;

				// Bit flags per row. (3 or 4 is usually good)
				int elemsPerRow;
			} bitfield;
			struct _list_data {
				// List field names (headers)
				// Must be a vector of at least 'fields' strings.
				// If a name is nullptr, that field is skipped.
				const std::vector<std::string> *names;

				// Number of visible rows (0 for "default")
				int rows_visible;

				// Per-column attributes
				ListDataColAttrs_t col_attrs;
			} list_data;
		} desc;

		// Field data
		union _data {
			// Generic data for NULL
			uint64_t generic;

			// RFT_STRING
			const char *str;

			// RFT_BITFIELD
			uint32_t bitfield;

			// RFT_LISTDATA
			struct {
				union {
					// Standard RFT_LISTDATA
					const ListData_t *single;

					// RFT_LISTDATA_MULTI
					// - Key: Language code
					// - Value: Vector of rows.
					const ListDataMultiMap_t *multi;
				} data;

				union {
					// Checkbox bitfield
					// Requires RFT_LISTDATA_CHECKBOXES.
					uint32_t checkboxes;

					// Icons vector.
					// Requires RFT_LISTDATA_ICONS.
					const ListDataIcons_t *icons;
				} mxd;
			} list_data;

			// RFT_DATETIME (UNIX format)
			// NOTE: -1 is used to indicate
			// an invalid date/time.
			rp_time_t date_time;

			// RFT_AGE_RATINGS
			// See AgeRatingsCountry for field indexes.
			const age_ratings_t *age_ratings;

			// RFT_DIMENSIONS
			// Up to three image dimensions.
			// If a dimension is not present, set to 0.
			int dimensions[3];

			// RFT_STRING_MULTI
			// - Key: Language code ('en', 'es', etc; multi-char constant)
			// - Value: String
			const StringMultiMap_t *str_multi;
		} data;

		/**
		 * Validate ListDataFlags to ensure they don't have both Checkboxes and Icons set.
		 * Also verify that if icons is set, an icon vector is provided.
		 * @param hasCheckboxes	[out] True if RFT_LISTDATA_CHECKBOXES is set.
		 * @param hasIcons	[out] True if RFT_LISTDATA_ICONS is set.
		 * @return 0 if ListDataFlags is valid; non-zero if it is not.
		 */
		inline int validateListDataFlags(bool &hasCheckboxes, bool &hasIcons) const
		{
			assert(type == RomFields::RomFieldType::RFT_LISTDATA);
			if (type != RomFields::RomFieldType::RFT_LISTDATA) {
				return 1;
			}

			hasCheckboxes = !!(flags & RomFields::RFT_LISTDATA_CHECKBOXES);
			hasIcons = !!(flags & RomFields::RFT_LISTDATA_ICONS);
			assert(!(hasCheckboxes && hasIcons));
			if (hasCheckboxes && hasIcons) {
				return 2;
			}

			if (hasIcons) {
				assert(data.list_data.mxd.icons != nullptr);
				if (!data.list_data.mxd.icons) {
					// No icons vector...
					return 3;
				}
			}

			return 0;
		}
	};

public:
	/**
	 * Initialize a ROM Fields class.
	 */
	RomFields();
	~RomFields();

private:
	class Private;
	Private *const d_ptr;
public:
	RP_DISABLE_COPY(RomFields)

public:
	/** Field iterator types **/
	typedef std::vector<Field>::const_iterator const_iterator;

public:
	/** Field accessors **/

	/**
	 * Get the number of fields.
	 * @return Number of fields.
	 */
	int count(void) const;

	/**
	 * Is this RomFields empty?
	 * @return True if empty; false if not.
	 */
	bool empty(void) const;

	/**
	 * Get a ROM field.
	 * @param idx Field index
	 * @return ROM field, or nullptr if the index is invalid.
	 */
	const Field *at(int idx) const;

	/**
	 * Get a const iterator pointing to the beginning of the RomFields.
	 * @return Const iterator
	 */
	const_iterator cbegin(void) const;

	/**
	 * Get a const iterator pointing to the end of the RomFields.
	 * @return Const iterator
	 */
	const_iterator cend(void) const;

	/**
	 * Get a const iterator pointing to the beginning of the RomMetaData.
	 * Alias function required for range-based `for` loops.
	 * @return Const iterator
	 */
	const_iterator begin(void) const
	{
		return cbegin();
	}

	/**
	 * Get a const iterator pointing to the end of the RomMetaData.
	 * Alias function required for range-based `for` loops.
	 * @return Const iterator
	 */
	const_iterator end(void) const
	{
		return cend();
	}

public:
	/**
	 * Get the abbreviation of an age rating organization.
	 * (TODO: Full name function?)
	 * @param country Rating country.
	 * @return Abbreviation, or nullptr if invalid.
	 */
	static const char *ageRatingAbbrev(AgeRatingsCountry country);

	/**
	 * Decode an age rating into a human-readable string.
	 * This does not include the name of the rating organization.
	 * @param country Rating country
	 * @param rating Rating value
	 * @return Human-readable string, or empty string if the rating isn't active.
	 */
	static std::string ageRatingDecode(AgeRatingsCountry country, uint16_t rating);

	/**
	 * Decode all age ratings into a human-readable string.
	 * This includes the names of the rating organizations.
	 * @param age_ratings Age ratings
	 * @param newlines If true, print newlines after every four ratings.
	 * @return Human-readable string, or empty string if no ratings.
	 */
	static std::string ageRatingsDecode(const age_ratings_t *age_ratings, bool newlines = true);

public:
	/** Multi-language convenience functions **/

	/**
	 * Get a string from an RFT_STRING_MULTI field.
	 * @param pStr_multi StringMultiMap_t*
	 * @param def_lc Default language code
	 * @param user_lc User-specified language code
	 * @return Pointer to string, or nullptr if not found.
	 */
	static const std::string *getFromStringMulti(const StringMultiMap_t *pStr_multi, uint32_t def_lc, uint32_t user_lc);

	/**
	 * Get ListData_t from an RFT_LISTDATA_MULTI field.
	 * @param pListData_multi ListDataMultiMap_t*
	 * @param def_lc Default language code
	 * @param user_lc User-specified language code
	 * @return Pointer to ListData_t, or nullptr if not found.
	 */
	static const ListData_t *getFromListDataMulti(const ListDataMultiMap_t *pListData_multi, uint32_t def_lc, uint32_t user_lc);

public:
	/** Convenience functions for RomData subclasses **/

	/** Tabs **/

	/**
	 * Reserve space for tabs.
	 * @param n Desired tab count
	 */
	void reserveTabs(int n);

	/**
	 * Set the tab index for new fields.
	 * @param idx Tab index
	 */
	void setTabIndex(int tabIdx);

	/**
	 * Set a tab name.
	 * NOTE: An empty tab name will hide the tab.
	 * @param tabIdx Tab index
	 * @param name Tab name
	 */
	void setTabName(int tabIdx, const char *name);

	/**
	 * Add a tab to the end and select it.
	 * @param name Tab name
	 * @return Tab index
	 */
	int addTab(const char *name);

	/**
	 * Get the tab count.
	 * @return Tab count (highest tab index, plus 1)
	 */
	int tabCount(void) const;

	/**
	 * Get the name of the specified tab.
	 * @param tabIdx Tab index
	 * @return Tab name, or nullptr if no name is set.
	 */
	const char *tabName(int tabIdx) const;

	/**
	 * Get the default language code for RFT_STRING_MULTI and RFT_LISTDATA_MULTI.
	 * @return Default language code, or 0 if not set.
	 */
	uint32_t defaultLanguageCode(void) const;

	/** Fields **/

	/**
	 * Reserve space for fields.
	 * @param n Desired capacity
	 */
	void reserve(int n);

	/**
	 * Convert an array of char strings to a vector of std::string.
	 * This can be used for addField_bitfield() and addField_listData().
	 * @param strArray Array of strings
	 * @param count Number of strings (nullptrs will be handled as empty strings)
	 * @return Allocated std::vector<std::string>.
	 */
	static std::vector<std::string> *strArrayToVector(const char *const *strArray, size_t count);

	/**
	 * Convert an array of char strings to a vector of std::string.
	 * This can be used for addField_bitfield() and addField_listData().
	 * @tparam size std::array<> size
	 * @param strArray Array of strings
	 * @return Allocated std::vector<std::string>.
	 */
	template<size_t size>
	static inline std::vector<std::string> *strArrayToVector(const std::array<const char*, size> &strArray)
	{
		return strArrayToVector(strArray.data(), strArray.size());
	}

	/**
	 * Convert a vector of char strings to a vector of std::string.
	 * This can be used for addField_bitfield() and addField_listData().
	 * @param strVector Array of strings
	 * @return Allocated std::vector<std::string>.
	 */
	static inline std::vector<std::string> *strArrayToVector(const std::vector<const char*> &strVector)
	{
		return strArrayToVector(strVector.data(), strVector.size());
	}

	/**
	 * Convert an array of char strings to a vector of std::string.
	 * This can be used for addField_bitfield() and addField_listData().
	 * @param msgctxt i18n context
	 * @param strArray Array of strings
	 * @param count Number of strings (nullptrs will be handled as empty strings)
	 * @return Allocated std::vector<std::string>.
	 */
	static std::vector<std::string> *strArrayToVector_i18n(const char *msgctxt, const char *const *strArray, size_t count);

	/**
	 * Convert an array of char strings to a vector of std::string.
	 * This can be used for addField_bitfield() and addField_listData().
	 * @tparam size std::array<> size
	 * @param msgctxt i18n context
	 * @param strArray Array of strings
	 * @param count Number of strings (nullptrs will be handled as empty strings)
	 * @return Allocated std::vector<std::string>.
	 */
	template<size_t size>
	static inline std::vector<std::string> *strArrayToVector_i18n(const char *msgctxt, const std::array<const char*, size> &strArray)
	{
		return strArrayToVector_i18n(msgctxt, strArray.data(), strArray.size());
	}

	/**
	 * Convert a vector of char strings to a vector of std::string.
	 * This can be used for addField_bitfield() and addField_listData().
	 * @param msgctxt i18n context
	 * @param strVector Array of strings
	 * @param count Number of strings (nullptrs will be handled as empty strings)
	 * @return Allocated std::vector<std::string>.
	 */
	static inline std::vector<std::string> *strArrayToVector_i18n(const char *msgctxt, const std::vector<const char*> &strVector)
	{
		return strArrayToVector_i18n(msgctxt, strVector.data(), strVector.size());
	}

	enum TabOffset {
		TabOffset_Ignore = -1,
		TabOffset_AddTabs = -2,
	};

	/**
	 * Add fields from another RomFields object.
	 * @param other Source RomFields object
	 * @param tabOffset Tab index to add to the original tabs
	 *
	 * Special tabOffset values:
	 * - -1: Ignore the original tab indexes.
	 * - -2: Add tabs from the original RomFields.
	 *
	 * @return Field index of the last field added.
	 */
	int addFields_romFields(const RomFields *other, int tabOffset);

	/**
	 * Add string field data.
	 * @param name Field name
	 * @param str String (must be NULL-terminated)
	 * @param flags Formatting flags
	 * @return Field index, or -1 on error.
	 */
	int addField_string(const char *name, const char *str, unsigned int flags = 0);

	/**
	 * Add string field data. (std::string_view version)
	 * @param name Field name
	 * @param str String
	 * @param flags Formatting flags
	 * @return Field index, or -1 on error.
	 */
	int addField_string_sv(const char *name, std::string_view sv, unsigned int flags = 0);

	/**
	 * Add string field data. (std::string version)
	 * @param name Field name
	 * @param str String
	 * @param flags Formatting flags
	 * @return Field index, or -1 on error.
	 */
	inline int addField_string(const char *name, const std::string &str, unsigned int flags = 0)
	{
		return addField_string_sv(name, str, flags);
	}

	enum class Base {
		Dec,	// Decimal (Base 10)
		Hex,	// Hexadecimal (Base 16)
		Oct,	// Octal (Base 8)
	};

	/**
	 * Add string field data using a numeric value.
	 * @param name Field name
	 * @param val Numeric value
	 * @param base Base (If not decimal, a prefix will be added.)
	 * @param digits Number of leading digits (0 for none)
	 * @param flags Formatting flags
	 * @return Field index, or -1 on error.
	 */
	int addField_string_numeric(const char *name, uint32_t val, Base base = Base::Dec, int digits = 0, unsigned int flags = 0);

	/**
	 * Add a string field formatted like a hex dump
	 * @param name Field name
	 * @param buf Input bytes
	 * @param size Byte count
	 * @param flags Formatting flags
	 * @return Field index, or -1 on error.
	 */
	ATTR_ACCESS_SIZE(read_only, 3, 4)
	int addField_string_hexdump(const char *name, const uint8_t *buf, size_t size, unsigned int flags = 0);

	/**
	 * Add a string field formatted for an address range.
	 * @param name Field name
	 * @param start Start address
	 * @param end End address
	 * @param suffix Suffix string
	 * @param digits Number of leading digits (default is 8 for 32-bit)
	 * @param flags Formatting flags
	 * @return Field index, or -1 on error.
	 */
	int addField_string_address_range(const char *name,
		uint32_t start, uint32_t end,
		const char *suffix, int digits = 8, unsigned int flags = 0);

	/**
	 * Add a string field formatted for an address range.
	 * @param name Field name
	 * @param start Start address
	 * @param end End address
	 * @param digits Number of leading digits (default is 8 for 32-bit)
	 * @param flags Formatting flags
	 * @return Field index, or -1 on error.
	 */
	inline int addField_string_address_range(const char *name,
		uint32_t start, uint32_t end, int digits = 8, unsigned int flags = 0)
	{
		return addField_string_address_range(name, start, end, nullptr, digits, flags);
	}

	/**
	 * Add bitfield data.
	 * NOTE: This object takes ownership of the vector.
	 * @param name Field name
	 * @param bit_names Bit names
	 * @param elemsPerRow Number of elements per row
	 * @param bitfield Bitfield
	 * @return Field index, or -1 on error.
	 */
	int addField_bitfield(const char *name,
		const std::vector<std::string> *bit_names,
		int elemsPerRow, uint32_t bitfield);

	// Union for packing 64-bit time_t into a string for `is_timestamp` entries.
	typedef union _TimeString_t {
		rp_time_t time;
		char str[8];
	} TimeString_t;
	ASSERT_STRUCT(TimeString_t, 8);

	/**
	 * addField_listData() parameter struct
	 */
	struct AFLD_PARAMS {
		AFLD_PARAMS()
			: flags(0), rows_visible(0)
			, def_lc(0), headers(nullptr)
		{
			// NOTE: We can't add a constructor to ListDataColAttrs_t
			// because it's stored in a union above.
			col_attrs.align_headers = 0;
			col_attrs.align_data = 0;
			col_attrs.sizing = 0;
			col_attrs.sorting = 0;
			col_attrs.text_format = 0;
			col_attrs.sort_col = -1;
			col_attrs.sort_dir = COLSORTORDER_ASCENDING;
			col_attrs.is_timestamp = 0;
			col_attrs.dtflags = static_cast<DateTimeFlags>(0);

			data.single = nullptr;
			mxd.icons = nullptr;
		}
		AFLD_PARAMS(unsigned int flags, int rows_visible)
			: flags(flags), rows_visible(rows_visible)
			, def_lc(0), headers(nullptr)
		{
			// NOTE: We can't add a constructor to ListDataColAttrs_t
			// because it's stored in a union above.
			col_attrs.align_headers = 0;
			col_attrs.align_data = 0;
			col_attrs.sizing = 0;
			col_attrs.sorting = 0;
			col_attrs.text_format = 0;
			col_attrs.sort_col = -1;
			col_attrs.sort_dir = COLSORTORDER_ASCENDING;
			col_attrs.is_timestamp = 0;
			col_attrs.dtflags = static_cast<DateTimeFlags>(0);

			data.single = nullptr;
			mxd.icons = nullptr;
		}

		// Formatting
		unsigned int flags;
		int rows_visible;

		// Per-column attributes
		ListDataColAttrs_t col_attrs;

		// Default language code (RFT_LISTDATA_MULTI)
		uint32_t def_lc;

		// Data
		const std::vector<std::string> *headers;
		union {
			const ListData_t *single;
			const ListDataMultiMap_t *multi;
		} data;

		// Mutually-exclusive data
		union {
			// Checkbox bitfield
			// Requires RFT_LISTDATA_CHECKBOXES.
			uint32_t checkboxes;

			// Icons vector
			// Requires RFT_LISTDATA_ICONS.
			const ListDataIcons_t *icons;
		} mxd;
	};

	/**
	 * Add ListData.
	 * NOTE: This object takes ownership of the vectors.
	 * @param name Field name
	 * @param params Parameters
	 *
	 * NOTE: If headers is nullptr, the column count will be
	 * determined using the first row in list_data.
	 *
	 * @return Field index, or -1 on error.
	 */
	int addField_listData(const char *name, const AFLD_PARAMS *params);

	/**
	 * Add DateTime.
	 * @param name Field name
	 * @param date_time Date/Time
	 * @param flags Date/Time flags
	 * @return Field index, or -1 on error.
	 */
	int addField_dateTime(const char *name, rp_time_t date_time, unsigned int flags = 0);

	/**
	 * Add age ratings.
	 * The array is copied into the RomFields struct.
	 * @param name Field name
	 * @param age_ratings Pointer to age ratings array
	 * @return Field index, or -1 on error.
	 */
	int addField_ageRatings(const char *name, const age_ratings_t &age_ratings);

	/**
	 * Add image dimensions.
	 * @param name Field name
	 * @param dimX X dimension
	 * @param dimY Y dimension
	 * @param dimZ Z dimension
	 * @return Field index, or -1 on error.
	 */
	int addField_dimensions(const char *name, int dimX, int dimY = 0, int dimZ = 0);

	/**
	 * Add image dimensions.
	 * @param name Field name
	 * @param dims Dimensions (3-element array)
	 * @return Field index, or -1 on error.
	 */
	inline int addField_dimensions(const char *name, const int dims[3])
	{
		return addField_dimensions(name, dims[0], dims[1], dims[2]);
	}

	/**
	 * Add a multi-language string.
	 * NOTE: This object takes ownership of the map.
	 * @param name Field name
	 * @param str_multi Map of strings with language codes
	 * @param def_lc Default language code
	 * @param flags Formatting flags
	 * @return Field index, or -1 on error.
	 */
	int addField_string_multi(const char *name, const StringMultiMap_t *str_multi,
		uint32_t def_lc = 'en', unsigned int flags = 0);
};

} // namespace LibRpBase
