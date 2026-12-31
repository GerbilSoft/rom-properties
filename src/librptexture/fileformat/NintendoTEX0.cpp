/***************************************************************************
 * ROM Properties Page shell extension. (librptexture)                     *
 * NintendoTEX0.cpp: Nintendo TEX0 texture reader.                         *
 *                                                                         *
 * Copyright (c) 2017-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "NintendoTEX0.hpp"
#include "FileFormat_p.hpp"

#include "tex0_structs.h"

// Other rom-properties libraries
#include "libi18n/i18n.hpp"
#include "librpbase/RomFields.hpp"
using namespace LibRpFile;
using LibRpBase::RomFields;

// librptexture
#include "ImageSizeCalc.hpp"
#include "img/rp_image.hpp"
#include "decoder/ImageDecoder_GCN.hpp"
#include "decoder/ImageDecoder_S3TC.hpp"
#include "decoder/PixelConversion.hpp"

// C++ STL classes
#include <map>
#include <string>
#include <vector>
using std::array;
using std::map;
using std::string;
using std::vector;

// Uninitialized vector class
#include "uvector.h"

// libfmt
#include "rp-libfmt.h"

namespace LibRpTexture {

class NintendoTEX0::Private final : public FileFormat::Private
{
public:
	explicit Private(NintendoTEX0 *q, const IRpFilePtr &file);

private:
	typedef FileFormat::Private super;
public:
	RP_DISABLE_COPY(Private)

public:
	/** TextureInfo **/
	static const array<const char*, 2+1> exts;
	static const array<const char*, 1+1> mimeTypes;
	static const TextureInfo textureInfo;

public:
	// NintendoTEX0 headers (byteswapped in the constructor)
	TEX0_FileHeader_t fileHeader;
	TEX0_TextureHeader_v3_t textureHeader;

	// Decoded image
	rp_image_ptr img_tex0;

	// Invalid pixel format message
	mutable string invalid_pixel_format;

	/**
	 * Load the image.
	 * @return Image, or nullptr on error.
	 */
	rp_image_const_ptr loadImage(void);
};

FILEFORMAT_IMPL(NintendoTEX0)

/** NintendoTEX0::Private **/

/* TextureInfo */
const array<const char*, 2+1> NintendoTEX0::Private::exts = {{
	".tex0",
	".tex",	// alternate

	nullptr
}};
const array<const char*, 1+1> NintendoTEX0::Private::mimeTypes = {{
	// Unofficial MIME types.
	// TODO: Get these upstreamed on FreeDesktop.org.
	"image/x-nintendo-tex0",

	nullptr
}};
const TextureInfo NintendoTEX0::Private::textureInfo = {
	exts.data(), mimeTypes.data()
};

NintendoTEX0::Private::Private(NintendoTEX0 *q, const IRpFilePtr &file)
	: super(q, file, &textureInfo)
{
	// Clear the structs and arrays.
	memset(&fileHeader, 0, sizeof(fileHeader));
}

/**
 * Load the image.
 * @return Image, or nullptr on error.
 */
rp_image_const_ptr NintendoTEX0::Private::loadImage(void)
{
	rp_image_ptr img;

	if (img_tex0) {
		// Image has already been loaded.
		// NOTE: Assigning to `img` for named-return-value optimization.
		img = img_tex0;
		return img;
	} else if (!this->isValid || !this->file) {
		// Can't load the image.
		return img;
	}

	// TODO: Consolidate with NintendoTEX0?

	// TODO: Handle mipmaps.
	int width = textureHeader.width;
	int height = textureHeader.height;

	// Sanity check: Maximum image dimensions of 32768x32768.
	assert(width > 0);
	assert(height > 0);
	assert(width <= 32768);
	assert(height <= 32768);
	if (width <= 0 || height <= 0 ||
	    width > 32768 || height > 32768)
	{
		// Invalid image dimensions.
		return img;
	}

	if (file->size() > 128*1024*1024) {
		// Sanity check: Texture file shouldn't be more than 128 MB.
		return img;
	}

	// Calculate the expected size based on the data format.
	// NOTE: File size may be smaller if it doesn't have the full vertical size.
	unsigned int expected_size;
	int tiled_width, tiled_height;
	switch (textureHeader.format) {
		default:
			assert(!"Format not supported!");
			return img;

		case TEX0_TEXTUREFORMAT_I4:	// I4, 8x8 tiles
		//case TEX0_TEXTUREFORMAT_CI4:	// CI4, 8x8 tiles
		case TEX0_TEXTUREFORMAT_CMPR:	// DXT1, 2x2 blocks of 4x4 tiles
			tiled_width = ALIGN_BYTES(8, width);
			tiled_height = ALIGN_BYTES(8, height);
			expected_size = tiled_width * tiled_height / 2;
			break;

		case TEX0_TEXTUREFORMAT_I8:	// I8, 8x4 tiles
		case TEX0_TEXTUREFORMAT_IA4:	// IA4, 8x4 tiles
		//case TEX0_TEXTUREFORMAT_CI8:	// CI8, 8x4 tiles
			tiled_width = ALIGN_BYTES(8, width);
			tiled_height = ALIGN_BYTES(4, height);
			expected_size = tiled_width * tiled_height;
			break;

		case TEX0_TEXTUREFORMAT_IA8:	// IA8, 4x4 tiles
		case TEX0_TEXTUREFORMAT_RGB565:	// RGB565, 4x4 tiles
		case TEX0_TEXTUREFORMAT_RGB5A3:	// RGB5A3, 4x4 tiles
		//case TEX0_TEXTUREFORMAT_CI14x2:	// CI14x2, 4x4 tiles
			tiled_width = ALIGN_BYTES(4, width);
			tiled_height = ALIGN_BYTES(4, height);
			expected_size = tiled_width * tiled_height * 2;
			break;

		case TEX0_TEXTUREFORMAT_RGBA8:	// RGBA8 (4x4 tiles in two cache lines; first is AR, second is GB)
			tiled_width = ALIGN_BYTES(4, width);
			tiled_height = ALIGN_BYTES(4, height);
			expected_size = tiled_width * tiled_height * 4;
			break;
	}

	// Read the image data.
	auto buf = aligned_uptr<uint8_t>(16, expected_size);
	size_t size = file->seekAndRead(fileHeader.section_offset, buf.get(), expected_size);
	if (size != expected_size) {
		// Read error.
		return img;
	}

	// Decode the image.
	switch (textureHeader.format) {
		default:
			assert(!"Format not supported!");
			return img;

		case TEX0_TEXTUREFORMAT_I4:	// I4, 8x8 tiles
			img = ImageDecoder::fromGcnI4(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;

		case TEX0_TEXTUREFORMAT_I8:	// I8, 8x4 tiles
			img = ImageDecoder::fromGcnI8(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;

		case TEX0_TEXTUREFORMAT_IA4:	// IA4, 4x8 tiles
			img = ImageDecoder::fromGcnIA4(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;

		case TEX0_TEXTUREFORMAT_IA8:	// IA8, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::A8L8,
				tiled_width, tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), expected_size);
			break;

		case TEX0_TEXTUREFORMAT_RGB565:	// RGB565, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::RGB565,
				tiled_width, tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), expected_size);
			break;

		case TEX0_TEXTUREFORMAT_RGB5A3:	// RGB5A3, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::RGB5A3,
				tiled_width, tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), expected_size);
			break;

		case TEX0_TEXTUREFORMAT_RGBA8:	// RGBA8 (4x4 tiles in two cache lines; first is AR, second is GB)
			img = ImageDecoder::fromGcnRGBA8(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;

		case TEX0_TEXTUREFORMAT_CMPR:	// DXT1, 2x2 blocks of 4x4 tiles
			img = ImageDecoder::fromDXT1_GCN(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;
	}

	// Crop the image if it isn't tile-aligned.
	if (width != tiled_width || height != tiled_height) {
		img->shrink(width, height);
	}

	img_tex0 = img;
	return img;
}

/** NintendoTEX0 **/

/**
 * Read a Nintendo TEX0 texture file.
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
NintendoTEX0::NintendoTEX0(const IRpFilePtr &file)
	: super(new Private(this, file))
{
	RP_D(NintendoTEX0);
	d->mimeType = "image/x-nintendo-tpl";
	d->textureFormatName = "NintendoTEX0";

	if (!d->file) {
		// Could not ref() the file handle.
		return;
	}

	// Read the TEX0 file header.
	d->file->rewind();
	size_t size = d->file->read(&d->fileHeader, sizeof(d->fileHeader));
	if (size != sizeof(d->fileHeader)) {
		// Read error.
		d->file.reset();
		return;
	}

	// Verify the file header magic number.
	if (d->fileHeader.magic != cpu_to_be32(TEX0_MAGIC)) {
		// Incorrect magic number.
		d->file.reset();
		return;
	}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
	// Byteswap the file header values.
	// NOTE: Excluding the magic number.
	d->fileHeader.file_size = be32_to_cpu(d->fileHeader.file_size);
	d->fileHeader.version = be32_to_cpu(d->fileHeader.version);
	d->fileHeader.offset_to_brres = be32_to_cpu(d->fileHeader.offset_to_brres);
	d->fileHeader.section_offset = be32_to_cpu(d->fileHeader.section_offset);
	d->fileHeader.name_offset = be32_to_cpu(d->fileHeader.name_offset);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

	assert(d->fileHeader.version == 3);
	if (d->fileHeader.version != 3) {
		// Not TEX0 version 3???
		d->file.reset();
		return;
	}

	if (d->fileHeader.section_offset <= sizeof(d->fileHeader)) {
		// Invalid section offset.
		d->file.reset();
		return;
	}

	// Load the texture header. (located immediately after the file header)
	size = d->file->read(&d->textureHeader, sizeof(d->textureHeader));
	if (size != sizeof(d->textureHeader)) {
		// Read error.
		d->file.reset();
		return;
	}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
	// Byteswap the texture header values.
	d->textureHeader.ci = be32_to_cpu(d->textureHeader.ci);
	d->textureHeader.width = be16_to_cpu(d->textureHeader.width);
	d->textureHeader.height = be16_to_cpu(d->textureHeader.height);
	d->textureHeader.format = be32_to_cpu(d->textureHeader.format);
	d->textureHeader.mipmaps = be32_to_cpu(d->textureHeader.mipmaps);
	d->textureHeader.min_mipmap = bef32_to_cpu(d->textureHeader.min_mipmap);
	d->textureHeader.max_mipmap = bef32_to_cpu(d->textureHeader.max_mipmap);
	d->textureHeader.unused0 = be32_to_cpu(d->textureHeader.unused0);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

	assert(d->textureHeader.ci == 0);
	if (d->textureHeader.ci != 0) {
		// CI image is not supported.
		d->file.reset();
		return;
	}

	// TODO: Handle mipmaps.

	// File is valid.
	d->isValid = true;

	// Cache the dimensions for the FileFormat base class.
	d->dimensions[0] = d->textureHeader.width;
	d->dimensions[1] = d->textureHeader.height;
}

/** Property accessors **/

/**
 * Get the pixel format, e.g. "RGB888" or "DXT1".
 * @return Pixel format, or nullptr if unavailable.
 */
const char *NintendoTEX0::pixelFormat(void) const
{
	RP_D(const NintendoTEX0);
	if (!d->isValid) {
		return nullptr;
	}

	// TODO: Consolidate with NintendoTPL?

	// TODO: Use an `invalid_pixel_format` field for "Unknown"?
	static const array<const char*, 15> tex0_pixelFormat = {{
		"I4", "I8", "IA4", "IA8",
		"RGB565", "RGB5A3", "RGBA8", nullptr,
		"CI4", "CI8", "CI14x2", nullptr,
		nullptr, nullptr, "DXT1",
	}};

	// Get the pixel format for the first texture.
	const uint32_t format = d->textureHeader.format;
	if (format < tex0_pixelFormat.size()) {
		const char *const fmt = tex0_pixelFormat[format];
		if (fmt) {
			return fmt;
		}
	}

	// Invalid pixel format.
	// Store an error message instead.
	if (d->invalid_pixel_format.empty()) {
		fmt::format_to(std::back_inserter(d->invalid_pixel_format),
			FSTR("{:s} (0x{:0>2X})"), C_("RomData", "Unknown"), format);
	}
	return d->invalid_pixel_format.c_str();
}

#ifdef ENABLE_LIBRPBASE_ROMFIELDS
/**
 * Get property fields for rom-properties.
 * @param fields RomFields object to which fields should be added.
 * @return Number of fields added, or 0 on error.
 */
int NintendoTEX0::getFields(RomFields *fields) const
{
	assert(fields != nullptr);
	if (!fields)
		return 0;

	RP_D(const NintendoTEX0);
	if (!d->isValid) {
		// Unknown file type.
		return -EIO;
	}

	// TODO: Add fields?
	return fields->count();
}
#endif /* ENABLE_LIBRPBASE_ROMFIELDS */

/** Image accessors **/

/**
 * Get the image.
 * For textures with mipmaps, this is the largest mipmap.
 * The image is owned by this object.
 * @return Image, or nullptr on error.
 */
rp_image_const_ptr NintendoTEX0::image(void) const
{
	RP_D(const NintendoTEX0);
	if (!d->isValid) {
		// Unknown file type.
		return {};
	}

	// Load the image.
	return const_cast<Private*>(d)->loadImage();
}

} // namespace LibRpTexture
