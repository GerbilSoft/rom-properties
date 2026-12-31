/***************************************************************************
 * ROM Properties Page shell extension. (librptexture)                     *
 * SegaDigitizer.cpp: Sega Digitizer 3 image reader.                       *
 *                                                                         *
 * Copyright (c) 2017-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "SegaDigitizer.hpp"
#include "FileFormat_p.hpp"

#include "dgt_structs.h"

// Other rom-properties libraries
#include "libi18n/i18n.hpp"
#include "librpbase/RomFields.hpp"
using namespace LibRpFile;
using LibRpBase::RomFields;

// librptexture
#include "ImageSizeCalc.hpp"
#include "img/rp_image.hpp"
#include "decoder/ImageDecoder_Linear.hpp"
#include "decoder/PixelConversion.hpp"

// C++ STL classes
#include <string>
#include <vector>
using std::array;
using std::string;
using std::vector;

// Uninitialized vector class
#include "uvector.h"

// libfmt
#include "rp-libfmt.h"

namespace LibRpTexture {

class SegaDigitizer::Private final : public FileFormat::Private
{
public:
	explicit Private(SegaDigitizer *q, const IRpFilePtr &file);

private:
	typedef FileFormat::Private super;
public:
	RP_DISABLE_COPY(Private)

public:
	/** TextureInfo **/
	static const array<const char*, 1+1> exts;
	static const array<const char*, 1+1> mimeTypes;
	static const TextureInfo textureInfo;

public:
	// Sega Digitizer 3 file and image header
	// TODO: Add support for multiple (animated) images?
	DGT_FileHeader_t fileHeader;
	DGT_ImageHeader_t imageHeader;

	// Decoded image
	rp_image_ptr img_dgt;

	/**
	 * Load the image.
	 * @return Image, or nullptr on error.
	 */
	rp_image_const_ptr loadImage(void);
};

FILEFORMAT_IMPL(SegaDigitizer)

/** SegaDigitizer::Private **/

/* TextureInfo */
const array<const char*, 1+1> SegaDigitizer::Private::exts = {{
	".dgt",

	nullptr
}};
const array<const char*, 1+1> SegaDigitizer::Private::mimeTypes = {{
	// Unofficial MIME types.
	// TODO: Get these upstreamed on FreeDesktop.org.
	"image/x-sega-digitizer-3",

	nullptr
}};
const TextureInfo SegaDigitizer::Private::textureInfo = {
	exts.data(), mimeTypes.data()
};

SegaDigitizer::Private::Private(SegaDigitizer *q, const IRpFilePtr &file)
	: super(q, file, &textureInfo)
{
	// Clear the structs and arrays.
	memset(&fileHeader, 0, sizeof(fileHeader));
	memset(&imageHeader, 0, sizeof(imageHeader));
}

/**
 * Load the image.
 * @return Image, or nullptr on error.
 */
rp_image_const_ptr SegaDigitizer::Private::loadImage(void)
{
	rp_image_ptr img;

	if (img_dgt) {
		// Image has already been loaded.
		// NOTE: Assigning to `img` for named-return-value optimization.
		img = img_dgt;
		return img;
	} else if (!this->isValid || !this->file) {
		// Can't load the image.
		return img;
	}

	// Sanity check: Maximum image dimensions of 32768x32768.
	assert(imageHeader.width > 0);
	assert(imageHeader.height > 0);
	assert(imageHeader.width <= 32768);
	assert(imageHeader.height <= 32768);
	if (imageHeader.width == 0 || imageHeader.height == 0 ||
	    imageHeader.width > 32768 || imageHeader.height > 32768)
	{
		// Invalid image dimensions.
		return img;
	}

	if (file->size() > 16*1024*1024) {
		// Sanity check: DGT files shouldn't be more than 16 MB.
		// Remember, they were made for late 1980s / early 1990s home computers.
		return img;
	}
	const uint32_t file_sz = static_cast<uint32_t>(file->size());

	// Read the palette.
	const unsigned int dgt_palette_addr = static_cast<unsigned int>(
		fileHeader.dataOffset + sizeof(imageHeader));
	const unsigned int texDataStartAddr  = static_cast<unsigned int>(
		fileHeader.dataOffset + imageHeader.pixelOffset);
	assert(texDataStartAddr > dgt_palette_addr);
	if (texDataStartAddr <= dgt_palette_addr) {
		// Invalid addresses...
		return img;
	}
	unsigned int dgt_palette_len = texDataStartAddr - dgt_palette_addr;
	assert(dgt_palette_len % sizeof(DGT_PaletteEntry_t) == 0);
	dgt_palette_len &= ~(sizeof(DGT_PaletteEntry_t) - 1);

	rp::uvector<DGT_PaletteEntry_t> dgt_palette;
	dgt_palette.resize(dgt_palette_len / sizeof(DGT_PaletteEntry_t));
	size_t size = file->seekAndRead(dgt_palette_addr, dgt_palette.data(), dgt_palette_len);
	if (size != dgt_palette_len) {
		// Error reading the palette.
		return img;
	}

	// Remap the input data to use the correct indexes, with byteswapping.
	vector<uint32_t> palette;
	palette.resize(65536);
	for (auto p : dgt_palette) {
		const uint16_t index = be16_to_cpu(p.index);
		assert(palette[index] == 0);
		if (palette[index] != 0) {
			// Duplicate color!
			return img;
		}

		palette[index] = PixelConversion::SegaSystemC_to_ARGB32(be16_to_cpu(p.color));
	}

	// Calculate the expected size.
	// NOTE: Already checked the first image size in the constructor.
	const unsigned int expected_size =
		static_cast<unsigned int>(imageHeader.width) *
		static_cast<unsigned int>(imageHeader.height) * 2U;
	if (expected_size == 0 || expected_size > file_sz) {
		// Invalid image size.
		return img;
	}

	// Read the image data.
	auto buf = aligned_uptr<uint16_t>(16, expected_size / sizeof(uint16_t));
	size = file->seekAndRead(texDataStartAddr, buf.get(), expected_size);
	if (size != expected_size) {
		// Read error.
		return img;
	}

	// FIXME: Add fromLinearCI16().
	// Cannot use fromLinear16() because it doesn't take a palette parameter.
	const uint16_t *pSrc = buf.get();
	img = std::make_shared<rp_image>(imageHeader.width, imageHeader.height, rp_image::Format::ARGB32);
	for (int y = 0; y < imageHeader.height; y++) {
		// TODO: Optimize by using pointer arithmetic. (probably after adding fromLinearCI16())
		uint32_t *pDest = static_cast<uint32_t*>(img->scanLine(y));
		for (int x = 0; x < imageHeader.width; x++, pSrc++, pDest++) {
			*pDest = palette[be16_to_cpu(*pSrc)];
		}
	}

	// Set the sBIT data.
	// TODO: 4,4,4 or 3,3,3 if the palette has MD-only color values?
	static const rp_image::sBIT_t sBIT = {5,5,5,0,0};
	img->set_sBIT(sBIT);

	img_dgt = img;
	return img;
}

/** SegaDigitizer **/

/**
 * Read a Sega Digitizer 3 image file.
 *
 * A ROM image must be opened by the caller. The file handle
 * will be ref()'d and must be kept open in order to load
 * data from the ROM image.
 *
 * To close the file, either delete this object or call close().
 *
 * NOTE: Check isValid() to determine if this is a valid ROM.
 *
 * @param file Open ROM image.
 */
SegaDigitizer::SegaDigitizer(const IRpFilePtr &file)
	: super(new Private(this, file))
{
	RP_D(SegaDigitizer);
	d->mimeType = "image/x-sega-digitizer-3";
	d->textureFormatName = "SegaDigitizer";

	if (!d->file) {
		// Could not ref() the file handle.
		return;
	}

	// Read the Sega Digitizer 3 file header.
	d->file->rewind();
	size_t size = d->file->read(&d->fileHeader, sizeof(d->fileHeader));
	if (size != sizeof(d->fileHeader)) {
		d->file.reset();
		return;
	}

	// Verify the file header signature.
	if (memcmp(d->fileHeader.signature, DGT_SIGNATURE, sizeof(d->fileHeader.signature)) != 0) {
		// Incorrect signature.
		d->file.reset();
		return;
	}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
	// Byteswap the file header values.
	// NOTE: Excluding unknown fields.
	d->fileHeader.dataOffset = be32_to_cpu(d->fileHeader.dataOffset);
	d->fileHeader.imageCount = be32_to_cpu(d->fileHeader.imageCount);
	d->fileHeader.dataSize = be32_to_cpu(d->fileHeader.dataSize);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

	// Verify the data offset is after the file header.
	if (d->fileHeader.dataOffset < sizeof(d->fileHeader)) {
		// Invalid data offset.
		d->file.reset();
		return;
	}

	// Verify the data offset plus data size is not more than the file size.
	if ((static_cast<off64_t>(d->fileHeader.dataOffset) + static_cast<off64_t>(d->fileHeader.dataSize)) > d->file->size()) {
		// File is too small.
		d->file.reset();
		return;
	}

	// Read the first image header.
	// TODO: Multiple image headers?
	size = d->file->seekAndRead(d->fileHeader.dataOffset, &d->imageHeader, sizeof(d->imageHeader));
	if (size != sizeof(d->imageHeader)) {
		d->file.reset();
		return;
	}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
	// Byteswap the image header values.
	// NOTE: Excluding unknown fields.
	d->imageHeader.pixelOffset = be32_to_cpu(d->imageHeader.pixelOffset);
	d->imageHeader.xpos = be16_to_cpu(d->imageHeader.xpos);
	d->imageHeader.ypos = be16_to_cpu(d->imageHeader.ypos);
	d->imageHeader.width = be16_to_cpu(d->imageHeader.width);
	d->imageHeader.height = be16_to_cpu(d->imageHeader.height);
	d->imageHeader.index = be16_to_cpu(d->imageHeader.index);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

	// Verify that the image's pixel offset (and total size) is valid.
	// Pixel data is a 16-bit palette index.
	off64_t expected_file_size = static_cast<off64_t>(d->fileHeader.dataOffset);
	expected_file_size += static_cast<off64_t>(d->imageHeader.pixelOffset);
	expected_file_size += (static_cast<off64_t>(d->imageHeader.width) * static_cast<off64_t>(d->imageHeader.height) * sizeof(uint16_t));
	if (expected_file_size > d->file->size()) {
		d->file.reset();
		return;
	}

	// File is valid.
	d->isValid = true;

	// Cache the dimensions for the FileFormat base class.
	d->dimensions[0] = d->imageHeader.width;
	d->dimensions[1] = d->imageHeader.height;
}

/** Property accessors **/

/**
 * Get the pixel format, e.g. "RGB888" or "DXT1".
 * @return Pixel format, or nullptr if unavailable.
 */
const char *SegaDigitizer::pixelFormat(void) const
{
	RP_D(const SegaDigitizer);
	if (!d->isValid) {
		return nullptr;
	}

	// TODO: Proper name for this pixel format?
	return "Sega Digitizer RGB555";
}

#ifdef ENABLE_LIBRPBASE_ROMFIELDS
/**
 * Get property fields for rom-properties.
 * @param fields RomFields object to which fields should be added.
 * @return Number of fields added, or 0 on error.
 */
int SegaDigitizer::getFields(RomFields *fields) const
{
	assert(fields != nullptr);
	if (!fields)
		return 0;

	RP_D(const SegaDigitizer);
	if (!d->isValid) {
		// Unknown file type.
		return -EIO;
	}

	const int initial_count = fields->count();
	fields->reserve(initial_count + 1);	// Maximum of 1 field

	// Number of images
	fields->addField_string_numeric(C_("FileFormat", "# of Images"), d->fileHeader.imageCount);

	// TODO: Add fields?
	return 0;
}
#endif /* ENABLE_LIBRPBASE_ROMFIELDS */

/** Image accessors **/

/**
 * Get the image.
 * For textures with mipmaps, this is the largest mipmap.
 * The image is owned by this object.
 * @return Image, or nullptr on error.
 */
rp_image_const_ptr SegaDigitizer::image(void) const
{
	RP_D(const SegaDigitizer);
	if (!d->isValid) {
		// Unknown file type.
		return {};
	}

	// Load the image.
	return const_cast<Private*>(d)->loadImage();
}

} // namespace LibRpTexture
