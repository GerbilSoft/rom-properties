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
	// NintendoTPL file header (byteswapped in the constructor)
	TPL_FileHeader_t fileHeader;
	// Texture offset table (*not* byteswapped; byteswap on access!!)
	rp::uvector<TPL_TextureOffset_t> textureOffset;

	// NintendoTPL per-texture headers
	// Loaded and byteswapped on demand via loadTextureInfo().
	struct TextureHeaders_t {
		TPL_TextureHeader_t textureHeader;
		TPL_PaletteHeader_t paletteHeader;
	};
	map<unsigned int, TextureHeaders_t> map_textureHeaders;

	// Decoded image
	rp_image_ptr img_tpl;

	// Invalid pixel format message
	mutable string invalid_pixel_format;

	/**
	 * Load texture information for the specified texture number.
	 * @param num Texture number
	 * @return Pointer to TextureHeaders_t on success; nullptr if out of range.
	 */
	const TextureHeaders_t *loadTextureInfo(unsigned int num);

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
	".tpl",

	nullptr
}};
const array<const char*, 1+1> NintendoTPL::Private::mimeTypes = {{
	// Unofficial MIME types.
	// TODO: Get these upstreamed on FreeDesktop.org.
	"image/x-nintendo-tpl",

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
}

/**
 * Load texture information for the specified texture number.
 * @param num Texture number
 * @return Pointer to TextureHeaders_t on success; nullptr if out of range.
 */
const NintendoTPL::Private::TextureHeaders_t *NintendoTPL::Private::loadTextureInfo(unsigned int num)
{
	// fileHeader must have already been loaded and byteswapped.
	assert(num < fileHeader.num_textures);
	if (num >= fileHeader.num_textures) {
		// Texture number is out of range.
		return nullptr;
	}

	// Did we already load this texture's information?
	auto iter = map_textureHeaders.find(num);
	if (iter != map_textureHeaders.end()) {
		// We did! Return it.
		return &(iter->second);
	}

	// Initialize the textureHeaders struct for this texture number.
	TextureHeaders_t &tex = map_textureHeaders[num];

	const uint32_t tex_header_offset = be32_to_cpu(textureOffset[num].header_offset);
	size_t size = file->seekAndRead(tex_header_offset, &tex.textureHeader, sizeof(tex.textureHeader));
	if (size != sizeof(tex.textureHeader)) {
		// Seek and/or read error.
		map_textureHeaders.erase(num);
		return nullptr;
	}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
	// Byteswap the texture header values.
	tex.textureHeader.height = be16_to_cpu(tex.textureHeader.height);
	tex.textureHeader.width = be16_to_cpu(tex.textureHeader.width);
	tex.textureHeader.format = be32_to_cpu(tex.textureHeader.format);
	tex.textureHeader.data_offset = be32_to_cpu(tex.textureHeader.data_offset);
	tex.textureHeader.wrap_s = be32_to_cpu(tex.textureHeader.wrap_s);
	tex.textureHeader.wrap_t = be32_to_cpu(tex.textureHeader.wrap_t);
	tex.textureHeader.min_filter = be32_to_cpu(tex.textureHeader.min_filter);
	tex.textureHeader.mag_filter = be32_to_cpu(tex.textureHeader.mag_filter);
	tex.textureHeader.lod_bias = bef32_to_cpu(tex.textureHeader.lod_bias);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

	// Verify the data offset is after the texture header.
	if (tex.textureHeader.data_offset < tex_header_offset) {
		// Invalid data offset.
		map_textureHeaders.erase(num);
		return nullptr;
	}

	// Verify the data offset is not past the file size.
	// TODO: Calculate expected data size.
	const off64_t file_size = file->size();
	if (static_cast<off64_t>(tex.textureHeader.data_offset) >= file_size) {
		// File is too small.
		map_textureHeaders.erase(num);
		return nullptr;
	}

	// Read the first texture's palette header if it's present.
	const uint32_t tex_palette_offset = be32_to_cpu(textureOffset[num].palette_offset);
	if (tex_palette_offset == 0) {
		// No palette. Zero out the header and return.
		memset(&tex.paletteHeader, 0, sizeof(tex.paletteHeader));
		return &tex;
	}

	size = file->seekAndRead(tex_palette_offset, &tex.paletteHeader, sizeof(tex.paletteHeader));
	if (size != sizeof(tex.paletteHeader)) {
		// Seek and/or read error.
		map_textureHeaders.erase(num);
		return nullptr;
	}

#if SYS_BYTEORDER != SYS_BIG_ENDIAN
	// Byteswap the palette header values.
	tex.paletteHeader.n_items = be16_to_cpu(tex.paletteHeader.n_items);
	tex.paletteHeader.format = be32_to_cpu(tex.paletteHeader.format);
	tex.paletteHeader.data_offset = be32_to_cpu(tex.paletteHeader.data_offset);
#endif /* SYS_BYTEORDER != SYS_BIG_ENDIAN */

	// Verify the data offset is after the palette header.
	if (tex.paletteHeader.data_offset < tex_palette_offset) {
		// Invalid data offset.
		map_textureHeaders.erase(num);
		return nullptr;
	}

	// Verify the data offset is not past the file size.
	// TODO: Calculate expected data size.
	if (static_cast<off64_t>(tex.paletteHeader.data_offset) >= file_size) {
		// File is too small.
		map_textureHeaders.erase(num);
		return nullptr;
	}

	// Headers loaded.
	return &tex;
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

	// TODO: Handle more than texture number 0.

	// Get the texture headers for texture number 0.
	const TextureHeaders_t *const tex = loadTextureInfo(0);
	assert(tex != nullptr);
	if (!tex) {
		// Unable to load the texture headers...
		return img;
	}

	// Sanity check: Maximum image dimensions of 32768x32768.
	assert(tex->textureHeader.width > 0);
	assert(tex->textureHeader.height > 0);
	assert(tex->textureHeader.width <= 32768);
	assert(tex->textureHeader.height <= 32768);
	if (tex->textureHeader.width == 0 || tex->textureHeader.height == 0 ||
	    tex->textureHeader.width > 32768 || tex->textureHeader.height > 32768)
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
	int width = tex->textureHeader.width;
	int height = tex->textureHeader.height;
	int tiled_width, tiled_height;
	switch (tex->textureHeader.format) {
		default:
			assert(!"Format not supported!");
			return img;

		case TPL_TEXTUREFORMAT_I4:	// I4, 8x8 tiles
		case TPL_TEXTUREFORMAT_CI4:	// CI4, 8x8 tiles
		case TPL_TEXTUREFORMAT_CMPR:	// DXT1, 2x2 blocks of 4x4 tiles
			tiled_width = ALIGN_BYTES(8, width);
			tiled_height = ALIGN_BYTES(8, height);
			expected_size = tiled_width * tiled_height / 2;
			break;

		case TPL_TEXTUREFORMAT_I8:	// I8, 8x4 tiles
		case TPL_TEXTUREFORMAT_IA4:	// IA4, 8x4 tiles
		case TPL_TEXTUREFORMAT_CI8:	// CI8, 8x4 tiles
			tiled_width = ALIGN_BYTES(8, width);
			tiled_height = ALIGN_BYTES(4, height);
			expected_size = tiled_width * tiled_height;
			break;

		case TPL_TEXTUREFORMAT_IA8:	// IA8, 4x4 tiles
		case TPL_TEXTUREFORMAT_RGB565:	// RGB565, 4x4 tiles
		case TPL_TEXTUREFORMAT_RGB5A3:	// RGB5A3, 4x4 tiles
		case TPL_TEXTUREFORMAT_CI14x2:	// CI14x2, 4x4 tiles
			tiled_width = ALIGN_BYTES(4, width);
			tiled_height = ALIGN_BYTES(4, height);
			expected_size = tiled_width * tiled_height * 2;
			break;

		case TPL_TEXTUREFORMAT_RGBA8:	// RGBA8 (4x4 tiles in two cache lines; first is AR, second is GB)
			tiled_width = ALIGN_BYTES(4, width);
			tiled_height = ALIGN_BYTES(4, height);
			expected_size = tiled_width * tiled_height * 4;
			break;
	}

	// Read the palette, if necessary.
	rp::uvector<uint16_t> palette;
	ImageDecoder::PixelFormat px_format = ImageDecoder::PixelFormat::Unknown;
	if (tex->paletteHeader.data_offset != 0) {
		// Sanity check: Verify number of palette entries.
		unsigned int max_palette_entries;
		switch (tex->textureHeader.format) {
			default:
				assert(!"Not a paletted format!");
				return img;

			case TPL_TEXTUREFORMAT_CI4:
				max_palette_entries = 16;
				break;
			case TPL_TEXTUREFORMAT_CI8:
				max_palette_entries = 256;
				break;
			case TPL_TEXTUREFORMAT_CI14x2:
				max_palette_entries = (1U << 14);
				break;
		}

		// Determine the pixel format.
		switch (tex->paletteHeader.format) {
			default:
				assert(!"Not a supported palette format!");
				return img;

			case TPL_PALETTEFORMAT_IA8:
				px_format = ImageDecoder::PixelFormat::A8L8;
				break;
			case TPL_PALETTEFORMAT_RGB565:
				px_format = ImageDecoder::PixelFormat::RGB565;
				break;
			case TPL_PALETTEFORMAT_RGB5A3:
				px_format = ImageDecoder::PixelFormat::RGB5A3;
				break;
		}

		assert(tex->paletteHeader.n_items <= max_palette_entries);
		if (tex->paletteHeader.n_items > max_palette_entries) {
			// Too many palette entries.
			return img;
		}

		// Read the palette.
		palette.resize(max_palette_entries);
		const size_t n_items_bytes = tex->paletteHeader.n_items * sizeof(uint16_t);
		size_t size = file->seekAndRead(tex->paletteHeader.data_offset, palette.data(), n_items_bytes);
		if (size != n_items_bytes) {
			// Seek and/or read error.
			return img;
		}

		// If the specified palette was smaller than the maximum size.
		// zero out the rest of the palette.
		if (tex->paletteHeader.n_items < max_palette_entries) {
			std::fill(palette.begin() + tex->paletteHeader.n_items, palette.end(), 0);
		}

		// NOTE: The GameCube CI4/CI8 decoder functions automatically
		// byteswap the palette from big-endian, so we don't need to
		// do that here.
	}

	// Read the image data.
	auto buf = aligned_uptr<uint8_t>(16, expected_size);
	size_t size = file->seekAndRead(tex->textureHeader.data_offset, buf.get(), expected_size);
	if (size != expected_size) {
		// Read error.
		return img;
	}

	// Decode the image.
	switch (tex->textureHeader.format) {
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

		case TPL_TEXTUREFORMAT_IA4:	// IA4, 4x8 tiles
			img = ImageDecoder::fromGcnIA4(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;

		case TPL_TEXTUREFORMAT_IA8:	// IA8, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::A8L8,
				tiled_width, tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), expected_size);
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

		case TPL_TEXTUREFORMAT_CI4:	// CI4, 8x8 tiles
			assert(!palette.empty());
			if (palette.empty()) {
				return img;
			}

			img = ImageDecoder::fromGcnCI4(px_format,
				tiled_width, tiled_height,
				buf.get(), expected_size,
				palette.data(), palette.size() * sizeof(uint16_t));
			break;

		case TPL_TEXTUREFORMAT_CI8:	// CI8, 8x8 tiles
			assert(!palette.empty());
			if (palette.empty()) {
				return img;
			}

			img = ImageDecoder::fromGcnCI8(px_format,
				tiled_width, tiled_height,
				buf.get(), expected_size,
				palette.data(), palette.size() * sizeof(uint16_t));
			break;

		case TPL_TEXTUREFORMAT_CI14x2:	// CI14x2, 4x4 tiles
			assert(!palette.empty());
			if (palette.empty()) {
				return img;
			}

			img = ImageDecoder::fromGcnCI14x2(px_format,
				tiled_width, tiled_height,
				buf.get(), expected_size,
				palette.data(), palette.size() * sizeof(uint16_t));
			break;

		case TPL_TEXTUREFORMAT_CMPR:	// DXT1, 2x2 blocks of 4x4 tiles
			img = ImageDecoder::fromDXT1_GCN(
				tiled_width, tiled_height,
				buf.get(), expected_size);
			break;
	}

	// Crop the image if it isn't tile-aligned.
	if (width != tiled_width || height != tiled_height) {
		img->shrink(width, height);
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
	const Private::TextureHeaders_t *const tex = d->loadTextureInfo(0);
	if (!tex) {
		// Unable to load the first texture header...
		d->map_textureHeaders.clear();
		d->textureOffset.clear();
		d->file.reset();
		return;
	}

	// File is valid.
	d->isValid = true;

	// Cache the dimensions for the FileFormat base class.
	d->dimensions[0] = tex->textureHeader.width;
	d->dimensions[1] = tex->textureHeader.height;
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
		nullptr, nullptr, "DXT1",
	}};

	// Get the pixel format for the first texture.
	const Private::TextureHeaders_t *const tex = const_cast<NintendoTPL::Private*>(d)->loadTextureInfo(0);
	if (!tex) {
		// No texture???
		// TODO: Check for *any* texture.
		return C_("RomData", "Unknown");
	}

	if (tex->textureHeader.format < tpl_pixelFormat.size()) {
		const char *const fmt = tpl_pixelFormat[tex->textureHeader.format];
		if (fmt) {
			return fmt;
		}
	}

	// Invalid pixel format.
	// Store an error message instead.
	if (d->invalid_pixel_format.empty()) {
		fmt::format_to(std::back_inserter(d->invalid_pixel_format),
			FSTR("{:s} (0x{:0>2X})"), C_("RomData", "Unknown"), tex->textureHeader.format);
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

	const int initial_count = fields->count();
	fields->reserve(initial_count + 2);	// Maximum of 2 fields

	// Does texture 0 have a palette?
	const Private::TextureHeaders_t *const tex = const_cast<NintendoTPL::Private*>(d)->loadTextureInfo(0);
	if (tex && tex->paletteHeader.data_offset != 0) {
		// Palette format
		static const char paletteFormat_tbl[3][8] = {
			"IA8",
			"RGB565",
			"RGB5A3",
		};

		const char *const palette_format_title = C_("NintendoTPL", "Palette Format");
		if (tex->paletteHeader.format < ARRAY_SIZE(paletteFormat_tbl)) {
			fields->addField_string(palette_format_title,
				paletteFormat_tbl[tex->paletteHeader.format]);
		} else {
			fields->addField_string(palette_format_title,
				fmt::format(FSTR("{:s} ({:d})"), C_("RomData", "Unknown"), tex->paletteHeader.format));
		}
	}

	// Number of textures
	fields->addField_string_numeric(C_("FileFormat", "# of Textures"), d->fileHeader.num_textures);

	// Finished reading the field data.
	// TODO: Add more fields?
	return (fields->count() - initial_count);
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
