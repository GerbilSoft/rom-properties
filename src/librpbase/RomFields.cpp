/***************************************************************************
 * ROM Properties Page shell extension. (librpbase)                        *
 * RomFields.cpp: ROM fields class.                                        *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "RomFields.hpp"

// Other rom-properties libraries
#include "libi18n/i18n.hpp"
#include "librptext/conversion.hpp"
using LibRpText::trimEnd;

// C++ STL classes
using std::string;
using std::unique_ptr;
using std::vector;

// libfmt
#include "rp-libfmt.h"

namespace LibRpBase {

class RP_LIBROMDATA_LOCAL RomFields::Private
{
public:
	Private();

public:
	RP_DISABLE_COPY(Private)

public:
	// ROM field structs
	vector<RomFields::Field> fields;

	// Tab names
	vector<string> tabNames;

	// Current tab index
	uint8_t tabIdx;

	// Default language code
	// Set by the first call to addField_string_multi()
	// and/or addField_listData with RFT_LISTDATA_MULTI.
	uint32_t def_lc;

public:
	/**
	 * Internal addField_string() called by both public functions.
	 * @param name
	 * @param nstr strdup()'d string value, or nullptr
	 * @param flags
	 * @return Metadata index, or -1 on error.
	 */
	int addField_string_int(const char *name, char *nstr, unsigned int flags);
};

/** RomFields::Private **/

RomFields::Private::Private()
	: tabIdx(0)
	, def_lc(0)
{ }

/** RomFields::Field **/

RomFields::Field::~Field()
{
	free(const_cast<char*>(name));

	switch (type) {
		case RomFieldType::RFT_INVALID:
			// Destroying an invalid field.
			// May have been the source object for std::move,
			// so we'll allow it.
			break;
		default:
			// ERROR!
			assert(!"Unsupported RomFields::RomFieldsType.");
			break;

		case RomFieldType::RFT_DATETIME:
		case RomFieldType::RFT_DIMENSIONS:
			// No data here.
			break;

		case RomFieldType::RFT_STRING:
			free(const_cast<char*>(data.str));
			break;
		case RomFieldType::RFT_BITFIELD:
			delete const_cast<vector<string>*>(desc.bitfield.names);
			break;
		case RomFieldType::RFT_LISTDATA:
			delete const_cast<vector<string>*>(desc.list_data.names);
			if (flags & RomFields::RFT_LISTDATA_MULTI) {
				delete const_cast<RomFields::ListDataMultiMap_t*>(data.list_data.data.multi);
			} else {
				delete const_cast<RomFields::ListData_t*>(data.list_data.data.single);
			}
			if (flags & RomFields::RFT_LISTDATA_ICONS) {
				delete const_cast<RomFields::ListDataIcons_t*>(data.list_data.mxd.icons);
			}
			break;
		case RomFieldType::RFT_AGE_RATINGS:
			delete const_cast<RomFields::age_ratings_t*>(data.age_ratings);
			break;
		case RomFieldType::RFT_STRING_MULTI:
			delete const_cast<RomFields::StringMultiMap_t*>(data.str_multi);
			break;
	}
}

/**
 * Copy constructor
 * @param other Other RomFields::Field object
 */
RomFields::Field::Field(const Field &other)
	: name(other.name ? strdup(other.name) : nullptr)
	, type(other.type)
	, tabIdx(other.tabIdx)
	, flags(other.flags)
{
	assert(other.name != nullptr);

	switch (other.type) {
		case RomFieldType::RFT_INVALID:
			assert(!"Field type is RFT_INVALID");
			break;
		default:
			assert(!"Unsupported RomFields::RomFieldsType.");
			break;

		case RomFieldType::RFT_STRING:
			this->data.str = (other.data.str ? strdup(other.data.str) : nullptr);
			break;
		case RomFieldType::RFT_BITFIELD:
			this->desc.bitfield.names = (other.desc.bitfield.names)
					? new vector<string>(*(other.desc.bitfield.names))
					: nullptr;
			this->desc.bitfield.elemsPerRow = other.desc.bitfield.elemsPerRow;
			this->data.bitfield = other.data.bitfield;
			break;
		case RomFieldType::RFT_LISTDATA:
			this->desc.list_data.names = (other.desc.list_data.names)
					? new vector<string>(*(other.desc.list_data.names))
					: nullptr;
			this->flags = other.flags;
			this->desc.list_data.rows_visible = other.desc.list_data.rows_visible;
			this->desc.list_data.col_attrs = other.desc.list_data.col_attrs;
			if (other.flags & RFT_LISTDATA_MULTI) {
				this->data.list_data.data.multi = (other.data.list_data.data.multi)
					? new ListDataMultiMap_t(*(other.data.list_data.data.multi))
					: nullptr;
			} else {
				this->data.list_data.data.single = (other.data.list_data.data.single)
					? new ListData_t(*(other.data.list_data.data.single))
					: nullptr;
			}
			if (other.flags & RFT_LISTDATA_ICONS) {
				// Icons: Copy the icon vector if set.
				this->data.list_data.mxd.icons = (other.data.list_data.mxd.icons)
					? new ListDataIcons_t(*(other.data.list_data.mxd.icons))
					: nullptr;
			} else {
				// No icons. Copy checkboxes.
				this->data.list_data.mxd.checkboxes = other.data.list_data.mxd.checkboxes;
			}
			break;
		case RomFieldType::RFT_DATETIME:
			this->data.date_time = other.data.date_time;
			break;
		case RomFieldType::RFT_AGE_RATINGS:
			this->data.age_ratings = (other.data.age_ratings)
					? new age_ratings_t(*other.data.age_ratings)
					: nullptr;
			break;
		case RomFieldType::RFT_DIMENSIONS:
			memcpy(this->data.dimensions, other.data.dimensions, sizeof(other.data.dimensions));
			break;
		case RomFieldType::RFT_STRING_MULTI:
			this->data.str_multi = (other.data.str_multi)
				? new StringMultiMap_t(*(other.data.str_multi))
				: nullptr;
			break;
	}
}

/**
 * Assignment operator
 *
 * NOTE: This only ensures that the string data is copied correctly.
 * It will not handle map index updates.
 *
 * @param other Other RomFields::Field object
 * @return *this
 */
RomFields::Field& RomFields::Field::operator=(Field other)
{
	// NOTE: The previous implementation used copy-on-swap, which seemed
	// to work fine on gcc and MSVC 2019/2022, but I just noticed a warning
	// in MSVC 2022:
	// warning C4717: 'std::swap<LibRpBase::RomFields::Field,0>': recursive on all control paths,
	//     function will cause runtime stack overflow
	// src\librpbase\RomFields.cpp(229): warning C4717: 'LibRpBase::RomFields::Field::operator=':
	//     recursive on all control paths, function will cause runtime stack overflow
	assert(other.name != nullptr);

	// Copying data, but *without* strdup() or new, since
	// the original Field will be set to RFT_INVALID.
	// NOTE: Using memcpy() to simplify things, even if it
	// results in slightly more memory copying than without it.
	assert(other.type != RomFieldType::RFT_INVALID);
	memcpy(&this->desc, &other.desc, sizeof(this->desc));
	memcpy(&this->data, &other.data, sizeof(this->data));

	// Reset the other object.
	other.name = nullptr;
	other.type = RomFieldType::RFT_INVALID;
	return *this;
}

/**
 * Move constructor
 *
 * NOTE: This only ensures that the string data is copied correctly.
 * It will not handle map index updates.
 *
 * @param other Other RomFields::Field object
 */
RomFields::Field::Field(Field &&other) noexcept
	: name(other.name)
	, type(other.type)
	, tabIdx(other.tabIdx)
	, flags(other.flags)
{
	// NOTE: The previous implementation used copy-on-swap, which worked
	// on gcc and MSVC 2019 but caused a stack overflow on MSVC 2015
	// due to repeatedly calling the move constructor.
	assert(other.name != nullptr);

	// Copying data, but *without* strdup() or new, since
	// the original Field will be set to RFT_INVALID.
	// NOTE: Using memcpy() to simplify things, even if it
	// results in slightly more memory copying than without it.
	assert(other.type != RomFieldType::RFT_INVALID);
	memcpy(&this->desc, &other.desc, sizeof(this->desc));
	memcpy(&this->data, &other.data, sizeof(this->data));

	// Reset the other object.
	other.name = nullptr;
	other.type = RomFieldType::RFT_INVALID;
}

/**
 * Move assignemnt constructor
 *
 * NOTE: This only ensures that the string data is copied correctly.
 * It will not handle map index updates.
 *
 * @param other Other RomFields::Field object
 * @return *this
 */
RomFields::Field& RomFields::Field::operator=(Field &&other) noexcept
{
	assert(other.name != nullptr);

	// Copying data, but *without* strdup() or new, since
	// the original Field will be set to RFT_INVALID.
	// NOTE: Using memcpy() to simplify things, even if it
	// results in slightly more memory copying than without it.
	this->name = other.name;
	this->type = other.type;
	this->tabIdx = other.tabIdx;
	this->flags = other.flags;

	assert(other.type != RomFieldType::RFT_INVALID);
	memcpy(&this->desc, &other.desc, sizeof(this->desc));
	memcpy(&this->data, &other.data, sizeof(this->data));

	// Reset the other object.
	// TODO: Is this needed for move assignment?
	other.name = nullptr;
	other.type = RomFieldType::RFT_INVALID;
	return *this;
}

/** RomFields **/

RomFields::RomFields()
	: d_ptr(new Private())
{ }

RomFields::~RomFields()
{
	delete d_ptr;
}

/**
 * Get the abbreviation of an age rating organization.
 * (TODO: Full name function?)
 * @param country Rating country
 * @return Abbreviation, or nullptr if invalid.
 */
const char *RomFields::ageRatingAbbrev(AgeRatingsCountry country)
{
	static constexpr char abbrevs[][8] = {
		"CERO", "ESRB", "",        "USK",
		"PEGI", "MEKU", "PEGI-PT", "BBFC",
		"ACB",  "GRB",  "CGSRR",   "OFLC",
	};
	static_assert(ARRAY_SIZE_I(abbrevs) == (int)AgeRatingsCountry::MaxAllocated,
		"Age Ratings abbrevations needs to be updated!");

	assert((int)country >= 0 && (int)country < ARRAY_SIZE_I(abbrevs));
	if ((int)country < 0 || (int)country >= ARRAY_SIZE_I(abbrevs)) {
		// Index is out of range.
		return nullptr;
	}

	if (abbrevs[(int)country][0] != 0) {
		return abbrevs[(int)country];
	}
	// Invalid country code.
	return nullptr;
}

/**
 * Decode an age rating into a human-readable string.
 * This does not include the name of the rating organization.
 * @param country Rating country
 * @param rating Rating value
 * @return Human-readable string, or empty string if the rating isn't active.
 */
string RomFields::ageRatingDecode(AgeRatingsCountry country, uint16_t rating)
{
	string s_ret;
	if (!(rating & AGEBF_ACTIVE)) {
		// Rating isn't active.
		return s_ret;
	}

	// Check for special statuses.
	const char *s_rating = nullptr;
	if (rating & RomFields::AGEBF_PROHIBITED) {
		// TODO: Better description?
		// tr: Prohibited.
		s_rating = C_("RomFields|AgeRating", "No");
	} else if (rating & RomFields::AGEBF_PENDING) {
		// Rating is pending.
		s_rating = "RP";
	} else if (rating & RomFields::AGEBF_NO_RESTRICTION) {
		// tr: No age restriction.
		s_rating = C_("RomFields|AgeRating", "All");
	} else {
		// Use the age rating.
		// TODO: Verify these.
		// TODO: Check for <= instead of exact matches?
		switch (country) {
			case AgeRatingsCountry::Japan:
				switch (rating & RomFields::AGEBF_MIN_AGE_MASK) {
					case 0:
						s_rating = "A";
						break;
					case 12:
						s_rating = "B";
						break;
					case 15:
						s_rating = "C";
						break;
					case 17:
						s_rating = "D";
						break;
					case 18:
						s_rating = "Z";
						break;
					default:
						// Unknown rating.
						break;
				}
				break;

			case AgeRatingsCountry::USA:
				switch (rating & RomFields::AGEBF_MIN_AGE_MASK) {
					case 3:
						s_rating = "eC";
						break;
					case 6:
						s_rating = "E";
						break;
					case 10:
						s_rating = "E10+";
						break;
					case 13:
						s_rating = "T";
						break;
					case 17:
						s_rating = "M";
						break;
					case 18:
						s_rating = "AO";
						break;
					default:
						// Unknown rating.
						break;
				}
				break;

			case AgeRatingsCountry::Australia:
				switch (rating & RomFields::AGEBF_MIN_AGE_MASK) {
					case 0:
						s_rating = "G";
						break;
					case 7:
					case 8:		// Wii U
						s_rating = "PG";
						break;
					case 13:	// Wii U
					case 14:
						s_rating = "M";
						break;
					case 15:
						s_rating = "MA15+";
						break;
					case 18:
						s_rating = "R18+";
						break;
					default:
						// Unknown rating.
						break;
				}
				break;

			case AgeRatingsCountry::NewZealand:
				switch (rating & RomFields::AGEBF_MIN_AGE_MASK) {
					case 0:
						s_rating = "G";
						break;
					case 7:
					case 8:		// Wii U
						s_rating = "PG";
						break;
					case 13:	// Wii U
					case 14:
						s_rating = "M";
						break;
					case 15:	// Wii U: One setting for R13/R15/R16/R18
						s_rating = "R";
						break;
					default:
						// Unknown rating.
						break;
				}
				break;

			default:
				// No special handling for this country.
				break;
		}
	}

	s_ret.reserve(8);
	if (s_rating) {
		s_ret = s_rating;
	} else {
		// No string rating.
		// Print the numeric value.
		s_ret = fmt::format_int(static_cast<unsigned int>(rating) & RomFields::AGEBF_MIN_AGE_MASK).str();
	}

	if (rating & RomFields::AGEBF_ONLINE_PLAY) {
		// Rating may change during online play.
		// TODO: Add a description of this somewhere.
		// Unicode U+00B0, encoded as UTF-8.
		s_ret += "\xC2\xB0";
	}

	return s_ret;
}

/**
 * Decode all age ratings into a human-readable string.
 * This includes the names of the rating organizations.
 * @param age_ratings Age ratings
 * @param newlines If true, print newlines after every four ratings.
 * @return Human-readable string, or empty string if no ratings.
 */
string RomFields::ageRatingsDecode(const age_ratings_t *age_ratings, bool newlines)
{
	string s_ret;
	assert(age_ratings != nullptr);
	if (!age_ratings) {
		return s_ret;
	}

	// Convert the age ratings field to a string.
	s_ret.reserve(64);
	unsigned int ratings_count = 0;
	for (size_t i = 0; i < age_ratings->size(); i++) {
		const uint16_t rating = age_ratings->at(i);
		if (!(rating & RomFields::AGEBF_ACTIVE)) {
			continue;
		}

		if (ratings_count > 0) {
			// Append a comma.
			if (newlines && ratings_count % 4 == 0) {
				// 4 ratings per line.
				s_ret += ",\n";
			} else {
				s_ret += ", ";
			}
		}

		const char *const abbrev = RomFields::ageRatingAbbrev((AgeRatingsCountry)i);
		if (abbrev) {
			s_ret += abbrev;
		} else {
			// Invalid age rating organization.
			// Use the numeric index.
			STRING_APPEND_FORMAT_INT(s_ret, i);
		}
		s_ret += '=';
		s_ret += ageRatingDecode(static_cast<AgeRatingsCountry>(i), rating);
		ratings_count++;
	}

	if (ratings_count == 0) {
		// tr: No age ratings.
		s_ret = C_("RomData", "None");
	}

	return s_ret;
}

/** Multi-language convenience functions **/

/**
 * Get a string from an RFT_STRING_MULTI field.
 * @param pStr_multi StringMultiMap_t*
 * @param def_lc Default language code
 * @param user_lc User-specified language code
 * @return Pointer to string, or nullptr if not found.
 */
const string *RomFields::getFromStringMulti(const StringMultiMap_t *pStr_multi, uint32_t def_lc, uint32_t user_lc)
{
	assert(pStr_multi != nullptr);
	assert(!pStr_multi->empty());
	if (pStr_multi->empty()) {
		return nullptr;
	}

	if (user_lc != 0) {
		// Search for the user-specified lc first.
		auto iter_sm = pStr_multi->find(user_lc);
		if (iter_sm != pStr_multi->end()) {
			// Found the user-specified lc.
			return &(iter_sm->second);
		}
	}

	if (def_lc != user_lc) {
		// Search for the ROM-default lc.
		auto iter_sm = pStr_multi->find(def_lc);
		if (iter_sm != pStr_multi->end()) {
			// Found the ROM-default lc.
			return &(iter_sm->second);
		}
	}

	// Not found. Return the first entry.
	return &(pStr_multi->cbegin()->second);
}

/**
 * Get ListData_t from an RFT_LISTDATA_MULTI field.
 * @param pListData_multi ListDataMultiMap_t*
 * @param def_lc Default language code
 * @param user_lc User-specified language code
 * @return Pointer to ListData_t, or nullptr if not found.
 */
const RomFields::ListData_t *RomFields::getFromListDataMulti(const ListDataMultiMap_t *pListData_multi, uint32_t def_lc, uint32_t user_lc)
{
	assert(pListData_multi != nullptr);
	assert(!pListData_multi->empty());
	if (pListData_multi->empty()) {
		return nullptr;
	}

	if (user_lc != 0) {
		// Search for the user-specified lc first.
		auto iter_ldm = pListData_multi->find(user_lc);
		if (iter_ldm != pListData_multi->end()) {
			// Found the user-specified lc.
			return &(iter_ldm->second);
		}
	}

	if (def_lc != user_lc) {
		// Search for the ROM-default lc.
		auto iter_ldm = pListData_multi->find(def_lc);
		if (iter_ldm != pListData_multi->end()) {
			// Found the ROM-default lc.
			return &(iter_ldm->second);
		}
	}

	// Not found. Return the first entry.
	return &(pListData_multi->cbegin()->second);
}


/** Field accessors **/

/**
 * Get the number of fields.
 * @return Number of fields.
 */
int RomFields::count(void) const
{
	RP_D(const RomFields);
	return static_cast<int>(d->fields.size());
}

/**
 * Is this RomFields empty?
 * @return True if empty; false if not.
 */
bool RomFields::empty(void) const
{
	RP_D(const RomFields);
	return d->fields.empty();
}

/**
 * Get a ROM field.
 * @param idx Field index.
 * @return ROM field, or nullptr if the index is invalid.
 */
const RomFields::Field *RomFields::at(int idx) const
{
	RP_D(const RomFields);
	if (idx < 0 || idx >= static_cast<int>(d->fields.size()))
		return nullptr;
	return &d->fields[idx];
}

/**
 * Get a const iterator pointing to the beginning of the RomFields.
 * @return Const iterator.
 */
RomFields::const_iterator RomFields::cbegin(void) const
{
	RP_D(const RomFields);
	return d->fields.cbegin();
}

/**
 * Get a const iterator pointing to the end of the RomFields.
 * @return Const iterator.
 */
RomFields::const_iterator RomFields::cend(void) const
{
	RP_D(const RomFields);
	return d->fields.cend();
}

/** Convenience functions for RomData subclasses **/

/** Tabs **/

/**
 * Reserve space for tabs.
 * @param n Desired tab count
 */
void RomFields::reserveTabs(int n)
{
	assert(n > 0);
	if (n > 0) {
		RP_D(RomFields);
		d->tabNames.reserve(n);
	}
}

/**
 * Set the tab index for new fields.
 * @param idx Tab index
 */
void RomFields::setTabIndex(int tabIdx)
{
	RP_D(RomFields);
	d->tabIdx = static_cast<uint8_t>(tabIdx);
	if (static_cast<int>(d->tabNames.size()) < tabIdx+1) {
		// Need to resize tabNames.
		d->tabNames.resize(tabIdx+1);
	}
}

/**
 * Set a tab name.
 * NOTE: An empty tab name will hide the tab.
 * @param tabIdx Tab index
 * @param name Tab name
 */
void RomFields::setTabName(int tabIdx, const char *name)
{
	assert(tabIdx >= 0);
	if (tabIdx < 0)
		return;

	RP_D(RomFields);
	if (static_cast<int>(d->tabNames.size()) < tabIdx+1) {
		// Need to resize tabNames.
		d->tabNames.resize(tabIdx+1);
	}

	d->tabNames[tabIdx] = (name ? name : "");
}

/**
 * Add a tab to the end and select it.
 * @param name Tab name
 * @return Tab index
 */
int RomFields::addTab(const char *name)
{
	RP_D(RomFields);
	d->tabNames.push_back(name);
	d->tabIdx = static_cast<uint8_t>(d->tabNames.size() - 1);
	return d->tabIdx;
}

/**
 * Get the tab count.
 * @return Tab count (highest tab index, plus 1)
 */
int RomFields::tabCount(void) const
{
	// NOTE: d->tabNames might be empty if
	// only a single tab is in use and no
	// tab name has been set.
	RP_D(const RomFields);
	int ret = static_cast<int>(d->tabNames.size());
	return (ret > 0 ? ret : 1);
}

/**
 * Get the name of the specified tab.
 * @param tabIdx Tab index
 * @return Tab name, or nullptr if no name is set.
 */
const char *RomFields::tabName(int tabIdx) const
{
	assert(tabIdx >= 0);
	if (tabIdx < 0)
		return nullptr;

	RP_D(const RomFields);
	if (tabIdx >= static_cast<int>(d->tabNames.size())) {
		// No tab name.
		return nullptr;
	}

	// NOTE: nullptr is returned if the name is empty.
	if (d->tabNames[tabIdx].empty())
		return nullptr;
	return d->tabNames[tabIdx].c_str();
}

/**
 * Get the default language code for RFT_STRING_MULTI and RFT_LISTDATA_MULTI.
 * @return Default language code, or 0 if not set.
 */
uint32_t RomFields::defaultLanguageCode(void) const
{
	RP_D(const RomFields);
	return d->def_lc;
}

/** Fields **/

/**
 * Reserve space for fields.
 * @param n Desired capacity
 */
void RomFields::reserve(int n)
{
	assert(n > 0);
	if (n > 0) {
		RP_D(RomFields);
		d->fields.reserve(n);
	}
}

/**
 * Convert an array of char strings to a vector of std::string.
 * This can be used for addField_bitfield() and addField_listData().
 * @param strArray Array of strings
 * @param count Number of strings (nullptrs will be handled as empty strings)
 * @return Allocated std::vector<std::string>.
 */
vector<string> *RomFields::strArrayToVector(const char *const *strArray, size_t count)
{
	vector<string> *pVec = new vector<string>();
	assert(count > 0);
	if (count == 0) {
		return pVec;
	}

	pVec->reserve(count);
	for (; count > 0; strArray++, count--) {
		// nullptr will be handled as empty strings.
		const char *const str = *strArray;
		if (str) {
			pVec->push_back(str);
		} else {
			pVec->push_back(string());
		}
	}

	return pVec;
}

/**
 * Convert an array of char strings to a vector of std::string.
 * This can be used for addField_bitfield() and addField_listData().
 * @param msgctxt i18n context
 * @param strArray Array of strings
 * @param count Number of strings (nullptrs will be handled as empty strings)
 * @return Allocated std::vector<std::string>.
 */
vector<string> *RomFields::strArrayToVector_i18n(const char *msgctxt, const char *const *strArray, size_t count)
{
#ifndef ENABLE_NLS
	// Mark msgctxt as unused here.
	RP_UNUSED(msgctxt);
#endif /* ENABLE_NLS */

	vector<string> *pVec = new vector<string>();
	assert(count > 0);
	if (count == 0) {
		return pVec;
	}

	pVec->reserve(count);
	for (; count > 0; strArray++, count--) {
		// nullptr will be handled as empty strings.
		const char *const str = *strArray;
		if (str) {
			pVec->push_back(pgettext_expr(msgctxt, str));
		} else {
			pVec->push_back(string());
		}
	}

	return pVec;
}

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
int RomFields::addFields_romFields(const RomFields *other, int tabOffset)
{
	RP_D(RomFields);

	assert(other != nullptr);
	if (!other)
		return -1;

	if (other->empty()) {
		// Nothing to add...
		return 0;
	}

	// TODO: More tab options:
	// - Add original tab names if present.
	// - Add all to specified tab or to current tab.
	// - Use absolute or relative tab offset.
	d->fields.reserve(d->fields.size() + other->count());

	// Do we need to add the other tabs?
	if (tabOffset == TabOffset_AddTabs) {
		// Add the other tabs.
		d->tabNames.reserve(d->tabNames.size() + other->d_ptr->tabNames.size());
		d->tabNames.insert(d->tabNames.end(),
			other->d_ptr->tabNames.cbegin(), other->d_ptr->tabNames.cend());

		// tabOffset will be the first new tab.
		tabOffset = d->tabIdx + 1;

		// Set the final tab index.
		d->tabIdx = static_cast<uint8_t>(d->tabNames.size() - 1);
	}

	// Copy the default language code if it hasn't been set yet.
	if (d->def_lc == 0) {
		d->def_lc = other->d_ptr->def_lc;
	}

	for (const Field &field_src : other->d_ptr->fields) {
		// Copy the field directly into the fields vector,
		// then adjust the tab index.
		d->fields.push_back(field_src);
		Field &field_dest = d->fields.back();
		field_dest.tabIdx = (tabOffset != -1 ? (field_dest.tabIdx + tabOffset) : d->tabIdx);
	}

	// Fields added.
	return static_cast<int>(d->fields.size() - 1);
}

/**
 * Internal addField_string() called by both public functions.
 * @param name
 * @param nstr strdup()'d string value, or nullptr
 * @param flags
 * @return Metadata index, or -1 on error.
 */
int RomFields::Private::addField_string_int(const char *name, char *nstr, unsigned int flags)
{
	// Trim the string if requested.
	if (nstr && (flags & STRF_TRIM_END)) {
		trimEnd(nstr);
		if (nstr[0] == '\0') {
			// String is now empty. Free it and use nullptr instead.
			free(nstr);
			nstr = nullptr;
		}
	}

	fields.emplace_back(name, RomFieldType::RFT_STRING, tabIdx, flags);
	Field &field = fields.back();
	field.data.str = nstr;
	return static_cast<int>(fields.size() - 1);
}

/**
 * Add string field data.
 * @param name Field name
 * @param str String (must be NULL-terminated)
 * @param flags Formatting flags
 * @return Field index, or -1 on error.
 */
int RomFields::addField_string(const char *name, const char *str, unsigned int flags)
{
	assert(name != nullptr);
	if (!name) {
		return -1;
	}

	// RFT_STRING
	char *nstr = (str ? strdup(str) : nullptr);
	if (!nstr) {
		return -1;	// TODO: Return -ENOMEM?
	}

	RP_D(RomFields);
	return d->addField_string_int(name, nstr, flags);
}

/**
 * Add string field data. (std::string_view version)
 * @param name Field name
 * @param str String
 * @param flags Formatting flags
 * @return Field index, or -1 on error.
 */
int RomFields::addField_string_sv(const char *name, std::string_view sv, unsigned int flags)
{
	assert(name != nullptr);
	if (!name) {
		return -1;
	}

	// RFT_STRING
	char *nstr;
	if (unlikely(sv.empty())) {
		nstr = nullptr;
	} else {
		// std::string_view is not necessarily NULL-terminated,
		// so we have to memcpy() the string and add a NULL terminator.
		const size_t str_size = sv.size();
		nstr = static_cast<char*>(malloc(str_size + 1));
		assert(nstr != nullptr);
		if (!nstr) {
			return -1;	// TODO: Return -ENOMEM?
		}
		memcpy(nstr, sv.data(), str_size);
		nstr[str_size] = '\0';
	}

	RP_D(RomFields);
	return d->addField_string_int(name, nstr, flags);
}

/**
 * Add string field data using a numeric value.
 * @param name Field name
 * @param val Numeric value
 * @param base Base (If not decimal, a prefix will be added.)
 * @param digits Number of leading digits (0 for none)
 * @param flags Formatting flags
 * @return Field index, or -1 on error.
 */
int RomFields::addField_string_numeric(const char *name, uint32_t val, Base base, int digits, unsigned int flags)
{
	assert(name != nullptr);
	if (!name)
		return -1;

	string str;
	switch (base) {
		case Base::Dec:
		default:
			fmt::format_to(std::back_inserter(str), FSTR("{:0>{}d}"), val, digits);
			break;
		case Base::Hex:
			if (unlikely(flags & STRF_HEX_LOWER)) {
				fmt::format_to(std::back_inserter(str), FSTR("0x{:0>{}x}"), val, digits);
			} else {
				fmt::format_to(std::back_inserter(str), FSTR("0x{:0>{}X}"), val, digits);
			}
			break;
		case Base::Oct:
			fmt::format_to(std::back_inserter(str), FSTR("0{:0>{}o}"), val, digits);
			break;
	}

	return addField_string(name, str, flags);
}

/**
 * Add a string field formatted like a hex dump
 * @param name Field name
 * @param buf Input bytes
 * @param size Byte count
 * @param flags Formatting flags
 * @return Field index, or -1 on error.
 */
int RomFields::addField_string_hexdump(const char *name, const uint8_t *buf, size_t size, unsigned int flags)
{
	assert(name != nullptr);
	if (!name)
		return -1;

	if (size == 0) {
		return addField_string(name, nullptr);
	}

	// Reserve 3 characters per byte.
	// (Two hex digits, plus one space.)
	unique_ptr<char[]> str(new char[size*3]);
	char *pStr = str.get();

	// Hexadecimal lookup table.
	static constexpr char hex_lookup[2][16] = {
		// Uppercase
		{'0','1','2','3','4','5','6','7',
		 '8','9','A','B','C','D','E','F'},

		// Lowercase
		{'0','1','2','3','4','5','6','7',
		 '8','9','a','b','c','d','e','f'},
	};
	const char *const tbl = (!(flags & STRF_HEX_LOWER) ? hex_lookup[0] : hex_lookup[1]);

	// Print the hexdump.
	if (!(flags & STRF_HEXDUMP_NO_SPACES)) {
		// Spaces.
		for (; size > 0; size--, buf++, pStr += 3) {
			pStr[0] = tbl[*buf >> 4];
			pStr[1] = tbl[*buf & 0x0F];
			pStr[2] = ' ';
		}
		// Remove the trailing space.
		*(pStr-1) = 0;
	} else {
		// No spaces.
		for (; size > 0; size--, buf++, pStr += 2) {
			pStr[0] = tbl[*buf >> 4];
			pStr[1] = tbl[*buf & 0x0F];
		}
		// NULL-terminate the string.
		*pStr = 0;
	}

	return addField_string(name, str.get(), flags);
}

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
int RomFields::addField_string_address_range(const char *name,
	uint32_t start, uint32_t end,
	const char *suffix, int digits, unsigned int flags)
{
	assert(name != nullptr);
	if (!name)
		return -1;

	// Maximum number of digits is 16. (64-bit)
	assert(digits >= 0);
	assert(digits <= 16);
	digits = std::min(std::max(0, digits), 16);

	// Address range
	string str;
	str.reserve(digits * 2 + (suffix ? 8+4 : 4));
	if (unlikely(flags & STRF_HEX_LOWER)) {
		fmt::format_to(std::back_inserter(str), FSTR("0x{:0>{}x} - 0x{:0>{}x}"), start, digits, end, digits);
	} else {
		fmt::format_to(std::back_inserter(str), FSTR("0x{:0>{}X} - 0x{:0>{}X}"), start, digits, end, digits);
	}
	if (suffix && suffix[0] != 0 && !str.empty()) {
		// Append a space and the specified suffix.
		str += ' ';
		str += suffix;
	}

	return addField_string(name, str, flags);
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
int RomFields::addField_bitfield(const char *name,
	const vector<string> *bit_names,
	int elemsPerRow, uint32_t bitfield)
{
	assert(name != nullptr);
	assert(bit_names != nullptr);
	if (!name || !bit_names)
		return -1;

	// RFT_BITFIELD
	RP_D(RomFields);
	d->fields.emplace_back(name, RomFieldType::RFT_BITFIELD, d->tabIdx, 0);
	Field &field = d->fields.back();

	field.desc.bitfield.names = bit_names;
	field.desc.bitfield.elemsPerRow = elemsPerRow;
	field.data.bitfield = bitfield;
	return static_cast<int>(d->fields.size() - 1);
}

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
int RomFields::addField_listData(const char *name, const AFLD_PARAMS *params)
{
	assert(name != nullptr);
	assert(params != nullptr);
	if (!name || !params)
		return -1;

	// RFT_LISTDATA_CHECKBOXES and RFT_LISTDATA_ICONS
	// are mutually exclusive.
	unsigned int flags = params->flags;
	assert((flags & (RFT_LISTDATA_CHECKBOXES | RFT_LISTDATA_ICONS)) !=
		(RFT_LISTDATA_CHECKBOXES | RFT_LISTDATA_ICONS));
	if ((flags & (RFT_LISTDATA_CHECKBOXES | RFT_LISTDATA_ICONS)) ==
	    (RFT_LISTDATA_CHECKBOXES | RFT_LISTDATA_ICONS))
	{
		// Invalid combination.
		// Allow it anyway, but without checkboxes or icons.
		// WARNING: This may result in a memory leak!
		flags &= ~(RFT_LISTDATA_CHECKBOXES | RFT_LISTDATA_ICONS);
	}

	// RFT_LISTDATA
	RP_D(RomFields);
	d->fields.emplace_back(name, RomFieldType::RFT_LISTDATA, d->tabIdx, params->flags);
	Field &field = d->fields.back();

	assert(params->rows_visible >= 0);
	if (params->rows_visible >= 0) {
		field.desc.list_data.rows_visible = params->rows_visible;
	} else {
		// Use 0 if the value is invalid.
		field.desc.list_data.rows_visible = 0;
	}
	field.desc.list_data.names = params->headers;
	field.desc.list_data.col_attrs = params->col_attrs;

	if (flags & RFT_LISTDATA_MULTI) {
		field.data.list_data.data.multi = params->data.multi;
		// Copy the default language code if it hasn't been set yet.
		if (d->def_lc == 0) {
			d->def_lc = params->def_lc;
		}
	} else {
		field.data.list_data.data.single = params->data.single;
	}

	if (flags & RFT_LISTDATA_CHECKBOXES) {
		field.data.list_data.mxd.checkboxes = params->mxd.checkboxes;
	} else if (flags & RFT_LISTDATA_ICONS) {
		assert(params->mxd.icons != nullptr);
		if (params->mxd.icons) {
			field.data.list_data.mxd.icons = params->mxd.icons;
		} else {
			// No icons. Remove the flag.
			field.flags &= ~RFT_LISTDATA_ICONS;
		}
	}
	field.tabIdx = d->tabIdx;
	return static_cast<int>(d->fields.size() - 1);
}

/**
 * Add DateTime.
 * @param name Field name
 * @param date_time Date/Time
 * @param flags Date/Time flags
 * @return Field index, or -1 on error.
 */
int RomFields::addField_dateTime(const char *name, rp_time_t date_time, unsigned int flags)
{
	assert(name != nullptr);
	if (!name)
		return -1;

	// RFT_DATETIME
	RP_D(RomFields);
	d->fields.emplace_back(name, RomFieldType::RFT_DATETIME, d->tabIdx, flags);
	Field &field = d->fields.back();

	field.data.date_time = date_time;
	return static_cast<int>(d->fields.size() - 1);
}

/**
 * Add age ratings.
 * The array is copied into the RomFields struct.
 * @param name Field name
 * @param age_ratings Pointer to age ratings array
 * @return Field index, or -1 on error.
 */
int RomFields::addField_ageRatings(const char *name, const age_ratings_t &age_ratings)
{
	assert(name != nullptr);
	if (!name)
		return -1;

	// RFT_AGE_RATINGS
	RP_D(RomFields);
	d->fields.emplace_back(name, RomFieldType::RFT_AGE_RATINGS, d->tabIdx, 0);
	Field &field = d->fields.back();

	field.data.age_ratings = new age_ratings_t(age_ratings);
	field.tabIdx = d->tabIdx;
	return static_cast<int>(d->fields.size() - 1);
}

/**
 * Add image dimensions.
 * @param name Field name
 * @param dimX X dimension
 * @param dimY Y dimension
 * @param dimZ Z dimension
 * @return Field index, or -1 on error.
 */
int RomFields::addField_dimensions(const char *name, int dimX, int dimY, int dimZ)
{
	assert(name != nullptr);
	if (!name)
		return -1;

	// RFT_DIMENSIONS
	RP_D(RomFields);
	d->fields.emplace_back(name, RomFieldType::RFT_DIMENSIONS, d->tabIdx, 0);
	Field &field = d->fields.back();

	field.data.dimensions[0] = dimX;
	field.data.dimensions[1] = dimY;
	field.data.dimensions[2] = dimZ;
	return static_cast<int>(d->fields.size() - 1);
}

/**
 * Add a multi-language string.
 * NOTE: This object takes ownership of the map.
 * @param name Field name
 * @param str_multi Map of strings with language codes
 * @param def_lc Default language code if no languages match
 * @param flags Formatting flags
 * @return Field index, or -1 on error.
 */
int RomFields::addField_string_multi(const char *name, const StringMultiMap_t *str_multi, uint32_t def_lc, unsigned int flags)
{
	assert(name != nullptr);
	if (!name)
		return -1;

	// RFT_STRING_MULTI
	RP_D(RomFields);
	d->fields.emplace_back(name, RomFieldType::RFT_STRING_MULTI, d->tabIdx, flags);
	Field &field = d->fields.back();

	if (d->def_lc == 0) {
		d->def_lc = def_lc;
	}

	field.data.str_multi = (str_multi ? str_multi : nullptr);
	return static_cast<int>(d->fields.size() - 1);
}

}
