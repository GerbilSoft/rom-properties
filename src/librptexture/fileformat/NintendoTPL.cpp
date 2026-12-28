/***************************************************************************
 * ROM Properties Page shell extension. (librptexture)                     *
 * NintendoTPL.cpp: Nintendo TPL texture reader.                           *
 *                                                                         *
 * Copyright (c) 2017-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "NintendoTPL.hpp"
#include "FileFormat_p.hpp"

#include "tpl_structs.h"

// Other rom-properties libraries
#include "libi18n/i18n.hpp"
using namespace LibRpFile;
using LibRpBase::RomFields;

// librptexture
#include "ImageSizeCalc.hpp"
#include "img/rp_image.hpp"
#include "decoder/ImageDecoder_GCN.hpp"
#include "decoder/ImageDecoder_S3TC.hpp"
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

class NintendoTPL::Private final : public FileFormat::Private
{
public:
	explicit Private(NintendoTPL *q, const IRpFilePtr &file);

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
	// NintendoTPL headers
	// TODO: Add support for multiple images?
	// NOTE: The not-rp::uvector structs are byteswapped on load.
	// The rp::uvector structs must be byteswapped on access.
	TPL_FileHeader_t fileHeader;
	rp::uvector<TPL_TextureOffset_t> textureOffset;
	TPL_TextureHeader_t textureHeader;
	TPL_PaletteHeader_t paletteHeader;

	// Decoded image
	rp_image_ptr img_tpl;

	// Invalid pixel format message
	mutable string invalid_pixel_format;

	/**
	 * Load the image.
	 * @return Image, or nullptr on error.
	 */
	rp_image_const_ptr loadImage(void);
};

FILEFORMAT_IMPL(NintendoTPL)

/** NintendoTPL::Private **/

/* TextureInfo */
const array<const char*, 1+1> NintendoTPL::Private::exts = {{
	".dgt",

	nullptr
}};
const array<const char*, 1+1> NintendoTPL::Private::mimeTypes = {{
	// Unofficial MIME types.
	// TODO: Get these upstreamed on FreeDesktop.org.
	"image/astc",

	nullptr
}};
const TextureInfo NintendoTPL::Private::textureInfo = {
	exts.data(), mimeTypes.data()
};

NintendoTPL::Private::Private(NintendoTPL *q, const IRpFilePtr &file)
	: super(q, file, &textureInfo)
{
	// Clear the structs and arrays.
	memset(&fileHeader, 0, sizeof(fileHeader));
	memset(&textureHeader, 0, sizeof(textureHeader));
	memset(&paletteHeader, 0, sizeof(paletteHeader));
}

/**
 * Load the image.
 * @return Image, or nullptr on error.
 */
rp_image_const_ptr NintendoTPL::Private::loadImage(void)
{
	rp_image_ptr img;

	if (img_tpl) {
		// Image has already been loaded.
		// NOTE: Assigning to `img` for named-return-value optimization.
		img = img_tpl;
		return img;
	} else if (!this->isValid || !this->file) {
		// Can't load the image.
		return img;
	}

	// Sanity check: Maximum image dimensions of 32768x32768.
	assert(textureHeader.width > 0);
	assert(textureHeader.height > 0);
	assert(textureHeader.width <= 32768);
	assert(textureHeader.height <= 32768);
	if (textureHeader.width == 0 || textureHeader.height == 0 ||
	    textureHeader.width > 32768 || textureHeader.height > 32768)
	{
		// Invalid image dimensions.
		printf("C\n");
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

		case TPL_TEXTUREFORMAT_I4:	// I4, 8x8 tiles
		case TPL_TEXTUREFORMAT_CI4:	// CI4, 8x8 tiles
		case TPL_TEXTUREFORMAT_CMP:	// S3TC, 2x2 blocks of 4x4 tiles
			tiled_width = ALIGN_BYTES(8, textureHeader.width);
			tiled_height = ALIGN_BYTES(8, textureHeader.height);
			expected_size = tiled_width * tiled_height / 2;
			break;

		case TPL_TEXTUREFORMAT_I8:	// I8, 8x4 tiles
		case TPL_TEXTUREFORMAT_IA4:	// IA4, 8x4 tiles
		case TPL_TEXTUREFORMAT_CI8:	// CI8, 8x4 tiles
			tiled_width = ALIGN_BYTES(8, textureHeader.width);
			tiled_height = ALIGN_BYTES(4, textureHeader.height);
			expected_size = tiled_width * tiled_height;
			break;

		case TPL_TEXTUREFORMAT_IA8:	// IA8, 4x4 tiles
		case TPL_TEXTUREFORMAT_RGB565:	// RGB565, 4x4 tiles
		case TPL_TEXTUREFORMAT_RGB5A3:	// RGB5A3, 4x4 tiles
		case TPL_TEXTUREFORMAT_CI14x2:	// CI14x2, 4x4 tiles
			tiled_width = ALIGN_BYTES(4, textureHeader.width);
			tiled_height = ALIGN_BYTES(4, textureHeader.height);
			expected_size = tiled_width * tiled_height * 2;
			break;

		case TPL_TEXTUREFORMAT_RGBA8:	// RGBA8 (4x4 tiles in two cache lines; first is AR, second is GB)
			tiled_width = ALIGN_BYTES(4, textureHeader.width);
			tiled_height = ALIGN_BYTES(4, textureHeader.height);
			expected_size = tiled_width * tiled_height * 4;
			break;
	}

	// TODO: Read the palette, if necessary.

	// Read the image data.
	auto buf = aligned_uptr<uint8_t>(16, expected_size);
	size_t size = file->seekAndRead(textureHeader.data_offset, buf.get(), expected_size);
	if (size != expected_size) {
		// Read error.
		return img;
	}

	// Decode the image.
	switch (textureHeader.format) {
		default:
			assert(!"Format not supported!");
			return img;

		case TPL_TEXTUREFORMAT_I4:	// I4, 8x8 tiles
			img = ImageDecoder::fromGcnI4(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;

		case TPL_TEXTUREFORMAT_I8:	// I8, 8x4 tiles
			img = ImageDecoder::fromGcnI8(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;

		case TPL_TEXTUREFORMAT_RGB565:	// RGB565, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::RGB565,
				tiled_width, tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), expected_size);
			break;

		case TPL_TEXTUREFORMAT_RGB5A3:	// RGB5A3, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::RGB5A3,
				tiled_width, tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), expected_size);
			break;

		case TPL_TEXTUREFORMAT_RGBA8:	// RGBA8 (4x4 tiles in two cache lines; first is AR, second is GB)
			img = ImageDecoder::fromGcnRGBA8(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;

		case TPL_TEXTUREFORMAT_CMP:	// S3TC, 2x2 blocks of 4x4 tiles
			img = ImageDecoder::fromDXT1_GCN(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;
	}

	// Crop the image if it isn't tile-aligned.
	if (textureHeader.width != tiled_width || textureHeader.height != tiled_height) {
		img->shrink(textureHeader.width, textureHeader.height);
	}

	img_tpl = img;
	return img;
}

/** NintendoTPL **/

/**
 * Read a Nintendo TPL texture file.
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
NintendoTPL::NintendoTPL(const IRpFilePtr &file)
	: super(new Private(this, file))
{
	RP_D(NintendoTPL);
	d->mimeType = "image/x-nintendo-tpl";
	d->textureFormatName = "NintendoTPL";

	if (!d->file) {
		// Could not ref() the file handle.
		return;
	}

	// Read the TPL file header.
	d->file->rewind();
	size_t size = d->file->read(&d->fileHeader, sizeof(d->fileHeader));
	if (size != sizeof(d->fileHeader)) {
		d->file.reset();
		return;
	}

	// Verify the file header magic number.
	if (d->fileHeader.magic != cpu_to_be32(TPL_MAGIC)) {
		// Incorrect magic number.
		d->file.reset();
		return;
	}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
	// Byteswap the file header values.
	// NOTE: Excluding the magic number.
	d->fileHeader.num_textures = be32_to_cpu(d->fileHeader.num_textures);
	d->fileHeader.header_size = be32_to_cpu(d->fileHeader.header_size);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

	if (d->fileHeader.num_textures <= 0) {
		// No textures???
		d->file.reset();
		return;
	}

	// Assume a maximum of 1,024 images.
	assert(d->fileHeader.num_textures <= 1024);
	const unsigned int num_textures = std::min(1024U, d->fileHeader.num_textures);
	d->textureOffset.resize(num_textures);

	// Texture offset table is immediately after the header.
	const size_t textureOffset_expected_size = static_cast<size_t>(num_textures) * sizeof(TPL_TextureOffset_t);
	size = d->file->seekAndRead(d->fileHeader.header_size, d->textureOffset.data(), textureOffset_expected_size);
	if (size != textureOffset_expected_size) {
		// Seek and/or read error.
		d->textureOffset.clear();
		d->file.reset();
		return;
	}

	// Read the first texture header.
	const uint32_t tex0_header_offset = be32_to_cpu(d->textureOffset[0].header_offset);
	size = d->file->seekAndRead(tex0_header_offset, &d->textureHeader, sizeof(d->textureHeader));
	if (size != sizeof(d->textureHeader)) {
		// Seek and/or read error.
		d->file.reset();
		return;
	}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
	// Byteswap the texture header values.
	d->textureHeader.height = be16_to_cpu(d->textureHeader.height);
	d->textureHeader.width = be16_to_cpu(d->textureHeader.width);
	d->textureHeader.format = be32_to_cpu(d->textureHeader.format);
	d->textureHeader.data_offset = be32_to_cpu(d->textureHeader.data_offset);
	d->textureHeader.wrap_s = be32_to_cpu(d->textureHeader.wrap_s);
	d->textureHeader.wrap_t = be32_to_cpu(d->textureHeader.wrap_t);
	d->textureHeader.min_filter = be32_to_cpu(d->textureHeader.min_filter);
	d->textureHeader.mag_filter = be32_to_cpu(d->textureHeader.mag_filter);
	d->textureHeader.lod_bias = bef32_to_cpu(d->textureHeader.lod_bias);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

	// Verify the data offset is after the texture header.
	if (d->textureHeader.data_offset < tex0_header_offset) {
		// Invalid data offset.
		d->file.reset();
		return;
	}

	// Verify the data offset is not past the file size.
	// TODO: Calculate expected data size.
	if (static_cast<off64_t>(d->textureHeader.data_offset) >= d->file->size()) {
		// File is too small.
		d->file.reset();
		return;
	}

	// Read the first texture's palette header if it's present.
	const uint32_t tex0_palette_offset = be32_to_cpu(d->textureOffset[0].palette_offset);
	if (tex0_palette_offset != 0) {
		size = d->file->seekAndRead(tex0_palette_offset, &d->paletteHeader, sizeof(d->paletteHeader));
		if (size != sizeof(d->paletteHeader)) {
			// Seek and/or read error.
			d->file.reset();
			return;
		}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
		// Byteswap the palette header values.
		d->paletteHeader.n_items = be16_to_cpu(d->paletteHeader.n_items);
		d->paletteHeader.format = be32_to_cpu(d->paletteHeader.format);
		d->paletteHeader.data_offset = be32_to_cpu(d->paletteHeader.data_offset);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

		// Verify the data offset is after the palette header.
		if (d->paletteHeader.data_offset < tex0_palette_offset) {
			// Invalid data offset.
			d->file.reset();
			return;
		}

		// Verify the data offset is not past the file size.
		// TODO: Calculate expected data size.
		if (static_cast<off64_t>(d->paletteHeader.data_offset) >= d->file->size()) {
			// File is too small.
			d->file.reset();
			return;
		}
	}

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
const char *NintendoTPL::pixelFormat(void) const
{
	RP_D(const NintendoTPL);
	if (!d->isValid) {
		return nullptr;
	}

	// TODO: Use an `invalid_pixel_format` field for "Unknown"?
	static const array<const char*, 15> tpl_pixelFormat = {{
		"I4", "I8", "IA4", "IA8",
		"RGB565", "RGB5A3", "RGBA8", nullptr,
		"CI4", "CI8", "CI14x2", nullptr,
		nullptr, nullptr, "S3TC",
	}};

	if (d->textureHeader.format < tpl_pixelFormat.size()) {
		const char *const fmt = tpl_pixelFormat[d->textureHeader.format];
		if (fmt) {
			return fmt;
		}
	}

	// Invalid pixel format.
	// Store an error message instead.
	if (d->invalid_pixel_format.empty()) {
		fmt::format_to(std::back_inserter(d->invalid_pixel_format),
			FSTR("{:s} (0x{:0>2X})"), C_("RomData", "Unknown"), d->textureHeader.format);
	}
	return d->invalid_pixel_format.c_str();
}

#ifdef ENABLE_LIBRPBASE_ROMFIELDS
/**
 * Get property fields for rom-properties.
 * @param fields RomFields object to which fields should be added.
 * @return Number of fields added, or 0 on error.
 */
int NintendoTPL::getFields(RomFields *fields) const
{
	assert(fields != nullptr);
	if (!fields)
		return 0;

	RP_D(const NintendoTPL);
	if (!d->isValid) {
		// Unknown file type.
		return -EIO;
	}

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
rp_image_const_ptr NintendoTPL::image(void) const
{
	RP_D(const NintendoTPL);
	if (!d->isValid) {
		// Unknown file type.
		return {};
	}

	// Load the image.
	return const_cast<Private*>(d)->loadImage();
}

} // namespace LibRpTexture
