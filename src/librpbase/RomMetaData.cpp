/***************************************************************************
 * ROM Properties Page shell extension. (librpbase)                        *
 * RomMetaData.cpp: ROM metadata class.                                    *
 *                                                                         *
 * Unlike RomFields, which shows all of the information of a ROM image in  *
 * a generic list, RomMetaData stores specific properties that can be used *
 * by the desktop environment's indexer.                                   *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "RomMetaData.hpp"

// Other rom-properties libraries
#include "librptext/conversion.hpp"
using LibRpText::trimEnd;

// C includes (C++ namespace)
#include <cassert>
#include <cstring>

// C++ STL classes
#include <array>
#include <limits>
using std::array;
using std::string;
using std::vector;

// libfmt
#include "rp-libfmt.h"

namespace LibRpBase {

class RomMetaData::Private
{
public:
	Private();

public:
	RP_DISABLE_COPY(Private)

public:
	// ROM field structs
	vector<RomMetaData::MetaData> metaData;

	// Mapping of Property to metaData indexes.
	// Index == Property
	// Value == metaData index (-1 for none)
	array<int8_t, static_cast<size_t>(Property::PropertyCount)> map_metaData;

	// Property type mapping
	static const array<PropertyType, static_cast<size_t>(Property::PropertyCount)> PropertyTypeMap;

	/**
	 * Add or overwrite a Property.
	 * @param name Property name
	 * @return Metadata property
	 */
	RomMetaData::MetaData *addProperty(Property name);

public:
	/**
	 * Internal addMetaData_string() called by both public functions.
	 * @param name
	 * @param nstr strdup()'d string value, or nullptr
	 * @param flags
	 * @return Metadata index, or -1 on error.
	 */
	int addMetaData_string_int(Property name, char *nstr, unsigned int flags);
};

/** RomMetaData::Private **/

// Property type mapping
const array<PropertyType, static_cast<size_t>(Property::PropertyCount)> RomMetaData::Private::PropertyTypeMap = {
	PropertyType::FirstPropertyType,	// first type is invalid

	// Audio
	PropertyType::Integer,	// BitRate
	PropertyType::Integer,	// Channels
	PropertyType::Integer,	// Duration
	PropertyType::String,	// Genre
	PropertyType::Integer,	// Sample Rate
	PropertyType::UnsignedInteger,	// Track number
	PropertyType::UnsignedInteger,	// Release Year
	PropertyType::String,	// Comment
	PropertyType::String,	// Artist
	PropertyType::String,	// Album
	PropertyType::String,	// AlbumArtist
	PropertyType::String,	// Composer
	PropertyType::String,	// Lyricist

	// Document
	PropertyType::String,	// Author
	PropertyType::String,	// Title
	PropertyType::String,	// Subject
	PropertyType::String,	// Generator
	PropertyType::Integer,	// PageCount
	PropertyType::Integer,	// WordCount
	PropertyType::Integer,	// LineCount
	PropertyType::String,	// Language
	PropertyType::String,	// Copyright
	PropertyType::String,	// Publisher
	PropertyType::Timestamp, // CreationDate
	PropertyType::Invalid,	// Keywords (FIXME)

	// Media
	PropertyType::Integer,	// Width
	PropertyType::Integer,	// Height
	PropertyType::Invalid,	// AspectRatio (FIXME: Float?)
	PropertyType::Integer,	// FrameRate

	// Images
	PropertyType::String,	// ImageMake
	PropertyType::String,	// ImageModel
	PropertyType::Timestamp, // ImageDateTime
	PropertyType::Invalid,	// ImageOrientation (FIXME)
	PropertyType::Invalid,	// PhotoFlash (FIXME)

	// Origin
	PropertyType::String,	// OriginUrl
	PropertyType::String,	// OriginEmailSubject
	PropertyType::String,	// OriginEmailSender
	PropertyType::String,	// OriginEmailMessageId

	// Audio
	PropertyType::UnsignedInteger,	// DiscNumber [TODO verify unsigned]
	PropertyType::String,	// Location
	PropertyType::String,	// Performer
	PropertyType::String,	// Ensemble
	PropertyType::String,	// Arranger
	PropertyType::String,	// Conductor
	PropertyType::String,	// Opus

	// Other
	PropertyType::String,	// Label
	PropertyType::String,	// Compilation
	PropertyType::String,	// License

	// Added in KF5 5.48
	PropertyType::Integer,	// Rating
	PropertyType::String,	// Lyrics

	// Added in KF5 5.53
	PropertyType::String,	// Description

	// Added in KF6 6.13
	PropertyType::String,	// Video Codec
	PropertyType::String,	// Audio Codec
	PropertyType::String,	// Pixel Format
	PropertyType::String,	// Color Space
	PropertyType::String,	// Assistive Alternate Description

	/** Custom properties! **/
	PropertyType::String,	// Game ID
	PropertyType::String,	// Title ID
	PropertyType::String,	// Media ID
	PropertyType::String,	// OS Version
	PropertyType::String,	// Encryption Key
	PropertyType::String,	// Region Code
	PropertyType::String,	// Category
	PropertyType::String,	// Ripped By
	PropertyType::String,	// Version
};

RomMetaData::Private::Private()
{
	assert(PropertyTypeMap[PropertyTypeMap.size()-1] != PropertyType::Invalid);
	map_metaData.fill(-1);
}

/**
 * Add or overwrite a Property.
 * @param name Property name
 * @return Metadata property
 */
RomMetaData::MetaData *RomMetaData::Private::addProperty(Property name)
{
	assert(name > Property::FirstProperty);
	assert(name < Property::PropertyCount);
	if (name <= Property::FirstProperty ||
	    name >= Property::PropertyCount)
	{
		return nullptr;
	}

	// Check if this metadata property was already added.
	RomMetaData::MetaData *pMetaData;
	if (map_metaData[static_cast<size_t>(name)] > -1) {
		// Already added. Overwrite it.
		pMetaData = &metaData[map_metaData[static_cast<size_t>(name)]];
		// If a string is present, delete it.
		if (pMetaData->type == PropertyType::String) {
			free(const_cast<char*>(pMetaData->data.str));
			pMetaData->data.str = nullptr;
		}
	} else {
		// Not added yet. Create a new one.
		assert(metaData.size() < 128);
		if (metaData.size() >= 128) {
			// Can't add any more properties...
			return nullptr;
		}

		metaData.emplace_back(name, static_cast<PropertyType>(PropertyTypeMap[static_cast<size_t>(name)]));
		const size_t idx = metaData.size() - 1;
		pMetaData = &metaData[idx];
		// NOTE: If this assertion fails, this property won't be mapped correctly!
		assert(idx <= std::numeric_limits<int8_t>::max());
		map_metaData[static_cast<int>(name)] = static_cast<int8_t>(idx);
	}

	return pMetaData;
}

/** RomMetaData::MetaData **/

/**
 * Initialize a RomMetaData::MetaData object.
 * Defaults to zero init.
 */
RomMetaData::MetaData::MetaData()
	: name(Property::Invalid)
	, type(PropertyType::Invalid)
{
	data.iptrvalue = 0;
}

/**
* Initialize a RomMetaData::MetaData object.
* Property data will be zero-initialized.
* @param name
* @param type
*/
RomMetaData::MetaData::MetaData(Property name, PropertyType type)
	: name(name)
	, type(type)
{
	data.iptrvalue = 0;
}

RomMetaData::MetaData::~MetaData()
{
	// Ensure allocated data values get deleted.
	switch (this->type) {
		default:
			// ERROR!
			assert(!"Unsupported RomMetaData PropertyType.");
			break;

		case PropertyType::Invalid:
			// Destroying an invalid property.
			// May have been the source object for std::move,
			// so we'll allow it.
			break;

		case PropertyType::Integer:
		case PropertyType::UnsignedInteger:
		case PropertyType::Timestamp:
		case PropertyType::Double:
			// No allocated data here.
			break;

		case PropertyType::String:
			free(const_cast<char*>(this->data.str));
			break;
	}
}

/**
 * Copy constructor
 *
 * NOTE: This only ensures that the string data is copied correctly.
 * It will not handle map index updates.
 *
 * @param other Other RomMetaData::MetaData object
 */
RomMetaData::MetaData::MetaData(const MetaData &other)
{
	assert(other.name != Property::Invalid);
	this->name = other.name;
	this->type = other.type;

	switch (other.type) {
		default:
			// ERROR!
			assert(!"Unsupported RomMetaData PropertyType.");
			this->data.iptrvalue = 0;
			break;

		case PropertyType::Integer:
			this->data.ivalue = other.data.ivalue;
			break;
		case PropertyType::UnsignedInteger:
			this->data.uvalue = other.data.uvalue;
			break;
		case PropertyType::Timestamp:
			this->data.timestamp = other.data.timestamp;
			break;
		case PropertyType::Double:
			this->data.dvalue = other.data.dvalue;
			break;

		case PropertyType::String:
			this->data.str = (other.data.str)
				? strdup(other.data.str)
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
 * @param other Other RomMetaData::MetaData object
 */
RomMetaData::MetaData& RomMetaData::MetaData::operator=(MetaData other)
{
	// Copy data, then reset the other MetaData object.
	this->name = other.name;
	this->type = other.type;
	memcpy(&this->data, &other.data, sizeof(this->data));
	other.name = Property::Invalid;
	other.type = PropertyType::Invalid;
	return *this;
}

/**
 * Move constructor
 *
 * NOTE: This only ensures that the string data is copied correctly.
 * It will not handle map index updates.
 *
 * @param other Other RomMetaData::MetaData object
 */
RomMetaData::MetaData::MetaData(MetaData &&other) noexcept
	: name(other.name)
	, type(other.type)
{
	// Copy data, then reset the other MetaData object.
	memcpy(&this->data, &other.data, sizeof(this->data));
	other.name = Property::Invalid;
	other.type = PropertyType::Invalid;
}

/**
 * Move assignment operator
 *
 * NOTE: This only ensures that the string data is copied correctly.
 * It will not handle map index updates.
 *
 * @param other Other RomMetaData::MetaData object
 */
RomMetaData::MetaData& RomMetaData::MetaData::operator=(MetaData &&other) noexcept
{
	// Copy data, then reset the other MetaData object.
	this->name = other.name;
	this->type = other.type;
	memcpy(&this->data, &other.data, sizeof(this->data));
	other.name = Property::Invalid;
	other.type = PropertyType::Invalid;
	return *this;
}

/** RomMetaData **/

/**
 * Initialize a ROM Fields class.
 * @param fields Array of metaData.
 * @param count Number of metaData.
 */
RomMetaData::RomMetaData()
	: d_ptr(new Private())
{ }

RomMetaData::~RomMetaData()
{
	delete d_ptr;
}

/** Metadata accessors. **/

/**
 * Get the number of metadata properties.
 * @return Number of metadata properties.
 */
int RomMetaData::count(void) const
{
	RP_D(const RomMetaData);
	return static_cast<int>(d->metaData.size());
}

/**
 * Is this RomMetaData empty?
 * @return True if empty; false if not.
 */
bool RomMetaData::empty(void) const
{
	RP_D(const RomMetaData);
	return d->metaData.empty();
}

/**
 * Get a metadata property, by index.
 * @param idx Metadata index
 * @return Metadata property, or nullptr if the index is invalid.
 */
const RomMetaData::MetaData *RomMetaData::at(int idx) const
{
	RP_D(const RomMetaData);
	if (idx < 0 || idx >= static_cast<int>(d->metaData.size())) {
		return nullptr;
	}
	return &d->metaData[idx];
}

/**
 * Get a metadata property, by name.
 * @param name Metadata property name
 * @return Metadata property, or nullptr if the property isn't set.
 */
RP_LIBROMDATA_PUBLIC
const RomMetaData::MetaData *RomMetaData::get(Property name) const
{
	RP_D(const RomMetaData);
	assert(name >= Property::FirstProperty);
	assert(name <= Property::LastProperty);
	if (name < Property::FirstProperty || name > Property::LastProperty) {
		return nullptr;
	}

	int8_t index = d->map_metaData[static_cast<size_t>(name)];
	return (index >= 0) ? &d->metaData[index] : nullptr;
}

/**
 * Get a const iterator pointing to the beginning of the RomMetaData.
 * @return Const iterator.
 */
RomMetaData::const_iterator RomMetaData::cbegin(void) const
{
	RP_D(const RomMetaData);
	return d->metaData.cbegin();
}

/**
 * Get a const iterator pointing to the end of the RomMetaData.
 * @return Const iterator.
 */
RomMetaData::const_iterator RomMetaData::cend(void) const
{
	RP_D(const RomMetaData);
	return d->metaData.cend();
}

/** Convenience functions for RomData subclasses. **/

/**
 * Reserve space for metadata.
 * @param n Desired capacity
 */
void RomMetaData::reserve(int n)
{
	assert(n > 0);
	if (n > 0) {
		RP_D(RomMetaData);
		d->metaData.reserve(n);
	}
}

/**
 * Add metadata from another RomMetaData object.
 *
 * If metadata properties with the same names already exist,
 * they will be overwritten.
 *
 * @param other Source RomMetaData object.
 * @return Metadata index of the last metadata added.
 */
int RomMetaData::addMetaData_metaData(const RomMetaData *other)
{
	RP_D(RomMetaData);

	assert(other != nullptr);
	if (!other)
		return -1;

	// TODO: More tab options:
	// - Add original tab names if present.
	// - Add all to specified tab or to current tab.
	// - Use absolute or relative tab offset.
	d->metaData.reserve(d->metaData.size() + other->count());

	for (const RomMetaData::MetaData &pSrc : *other) {
		assert(pSrc.name > Property::FirstProperty);
		assert(pSrc.name < Property::PropertyCount);
		if (pSrc.name <= Property::FirstProperty ||
		    pSrc.name >= Property::PropertyCount)
		{
			continue;
		}

		// TODO: Make use of the MetaData copy constructor?
		MetaData *const pDest = d->addProperty(pSrc.name);
		assert(pDest != nullptr);
		if (!pDest)
			break;
		assert(pDest->type == pSrc.type);
		if (pDest->type != pSrc.type)
			continue;	// TODO: Should be break?

		switch (pSrc.type) {
			case PropertyType::Integer:
				pDest->data.ivalue = pSrc.data.ivalue;
				break;
			case PropertyType::UnsignedInteger:
				pDest->data.uvalue = pSrc.data.uvalue;
				break;
			case PropertyType::String:
				// TODO: Don't add a property if the string value is nullptr?
				assert(pSrc.data.str != nullptr);
				pDest->data.str = (pSrc.data.str) ? strdup(pSrc.data.str) : nullptr;
				break;
			case PropertyType::Timestamp:
				pDest->data.timestamp = pSrc.data.timestamp;
				break;
			case PropertyType::Double:
				pDest->data.dvalue = pSrc.data.dvalue;
				break;
			default:
				// ERROR!
				assert(!"Unsupported RomMetaData PropertyType.");
				break;
		}
	}

	// Fields added.
	return static_cast<int>(d->metaData.size() - 1);
}

/**
 * Add an integer metadata property.
 *
 * If a metadata property with the same name already exists,
 * it will be overwritten.
 *
 * @param name Property name
 * @param val Integer value
 * @return Metadata index, or -1 on error.
 */
int RomMetaData::addMetaData_integer(Property name, int value)
{
	RP_D(RomMetaData);
	MetaData *const pMetaData = d->addProperty(name);
	assert(pMetaData != nullptr);
	if (!pMetaData)
		return -1;

	// Make sure this is an integer property.
	assert(pMetaData->type == PropertyType::Integer);
	if (pMetaData->type != PropertyType::Integer) {
		// TODO: Delete the property in this case?
		pMetaData->data.iptrvalue = 0;
		return -1;
	}

	pMetaData->data.ivalue = value;
	return d->map_metaData[static_cast<size_t>(name)];
}

/**
 * Add an unsigned integer metadata property.
 *
 * If a metadata property with the same name already exists,
 * it will be overwritten.
 *
 * @param name Property name
 * @param val Unsigned integer value
 * @return Metadata index, or -1 on error.
 */
int RomMetaData::addMetaData_uint(Property name, unsigned int value)
{
	RP_D(RomMetaData);
	MetaData *const pMetaData = d->addProperty(name);
	assert(pMetaData != nullptr);
	if (!pMetaData)
		return -1;

	// Make sure this is an unsigned integer property.
	assert(pMetaData->type == PropertyType::UnsignedInteger);
	if (pMetaData->type != PropertyType::UnsignedInteger) {
		// TODO: Delete the property in this case?
		pMetaData->data.iptrvalue = 0;
		return -1;
	}

	pMetaData->data.uvalue = value;
	return d->map_metaData[static_cast<size_t>(name)];
}

/**
 * Internal addMetaData_string() called by both public functions.
 * @param name
 * @param nstr strdup()'d string value, or nullptr
 * @param flags
 * @return Metadata index, or -1 on error.
 */
int RomMetaData::Private::addMetaData_string_int(Property name, char *nstr, unsigned int flags)
{
	// Trim the string if requested.
	if (nstr && (flags & STRF_TRIM_END)) {
		trimEnd(nstr);
		if (nstr[0] == '\0') {
			// String is now empty. Ignore it.
			free(nstr);
			return -1;
		}
	}

	MetaData *const pMetaData = addProperty(name);
	assert(pMetaData != nullptr);
	if (!pMetaData) {
		free(nstr);
		return -1;
	}

	// Make sure this is a string property.
	assert(pMetaData->type == PropertyType::String);
	if (pMetaData->type != PropertyType::String) {
		// TODO: Delete the property in this case?
		pMetaData->data.str = nullptr;
		free(nstr);
		return -1;
	}

	pMetaData->data.str = nstr;
	return map_metaData[static_cast<size_t>(name)];
}

/**
 * Add a string metadata property.
 *
 * If a metadata property with the same name already exists,
 * it will be overwritten.
 *
 * @param name Property name
 * @param str String value (must be NULL-terminated)
 * @param flags Formatting flags
 * @return Metadata index, or -1 on error.
 */
int RomMetaData::addMetaData_string(Property name, const char *str, unsigned int flags)
{
	if (!str || str[0] == '\0') {
		// Ignore empty strings.
		return -1;
	}
	char *const nstr = strdup(str);
	if (!nstr) {
		return -1;	// TODO: Return -ENOMEM?
	}

	RP_D(RomMetaData);
	return d->addMetaData_string_int(name, nstr, flags);
}

/**
 * Add a string metadata property. (std::string_view version)
 *
 * If a metadata property with the same name already exists,
 * it will be overwritten.
 *
 * @param name Property name
 * @param str String value
 * @param flags Formatting flags
 * @return Metadata index, or -1 on error.
 */
int RomMetaData::addMetaData_string_sv(Property name, std::string_view sv, unsigned int flags)
{
	if (sv.empty()) {
		// Ignore empty strings.
		return -1;
	}

	const size_t str_size = sv.size();
	char *const nstr = static_cast<char*>(malloc(str_size + 1));
	assert(nstr != nullptr);
	if (!nstr) {
		return -1;	// TODO: Return -ENOMEM?
	}
	memcpy(nstr, sv.data(), str_size);
	nstr[str_size] = '\0';

	RP_D(RomMetaData);
	return d->addMetaData_string_int(name, nstr, flags);
}

/**
 * Add a string metadata property using a numeric value.
 *
 * If a metadata property with the same name already exists,
 * it will be overwritten.
 *
 * @param name Property name
 * @param val Numeric value
 * @param base Base (If not decimal, a prefix will be added.)
 * @param digits Number of leading digits (0 for none)
 * @param flags Formatting flags
 * @return Field index, or -1 on error.
 */
int RomMetaData::addMetaData_string_numeric(Property name, uint32_t val, Base base, int digits, unsigned int flags)
{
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

	return addMetaData_string(name, str, flags);
}

/**
 * Add a timestamp metadata property.
 *
 * If a metadata property with the same name already exists,
 * it will be overwritten.
 *
 * @param name Property name
 * @param timestamp UNIX timestamp
 * @return Metadata index, or -1 on error.
 */
int RomMetaData::addMetaData_timestamp(Property name, rp_time_t timestamp)
{
	RP_D(RomMetaData);
	MetaData *const pMetaData = d->addProperty(name);
	assert(pMetaData != nullptr);
	if (!pMetaData)
		return -1;

	// Make sure this is a timestamp property.
	assert(pMetaData->type == PropertyType::Timestamp);
	if (pMetaData->type != PropertyType::Timestamp) {
		// TODO: Delete the property in this case?
		pMetaData->data.iptrvalue = 0;
		return -1;
	}

	pMetaData->data.timestamp = timestamp;
	return d->map_metaData[static_cast<size_t>(name)];
}

/**
 * Add a double-precision floating point metadata property.
 *
 * If a metadata property with the same name already exists,
 * it will be overwritten.
 *
 * @param name Property name
 * @param dvalue Double value
 * @return Metadata index, or -1 on error.
 */
int RomMetaData::addMetaData_double(Property name, double dvalue)
{
	RP_D(RomMetaData);
	MetaData *const pMetaData = d->addProperty(name);
	assert(pMetaData != nullptr);
	if (!pMetaData)
		return -1;

	// Make sure this is a timestamp property.
	assert(pMetaData->type == PropertyType::Double);
	if (pMetaData->type != PropertyType::Double) {
		// TODO: Delete the property in this case?
		pMetaData->data.iptrvalue = 0;
		return -1;
	}

	pMetaData->data.dvalue = dvalue;
	return d->map_metaData[static_cast<size_t>(name)];
}

} // namespace LibRpBase
