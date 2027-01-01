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

	// Decoded mipmaps
	// Mipmap 0 is the full image.
	vector<rp_image_ptr> mipmaps;

	// Mipmap sizes and start addresses.
	struct mipmap_data_t {
		uint32_t addr;		// start address
		uint32_t size;		// in bytes

		// Texture size, minus tile padding
		uint16_t width;
		uint16_t height;

		// Texture size, with tile padding
		uint16_t tiled_width;
		uint16_t tiled_height;
	};
	vector<mipmap_data_t> mipmap_data;

	// Invalid pixel format message
	mutable string invalid_pixel_format;

	/**
	 * Get the mipmap information.
	 * Called by loadImage().
	 * @return 0 on success; non-zero on error.
	 */
	int getMipmapInfo(void);

	/**
	 * Load the image.
	 * @param mip Mipmap number (0 == full image)
	 * @return Image, or nullptr on error.
	 */
	rp_image_const_ptr loadImage(int mip);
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
 * Get mipmap information.
 * Called by loadImage().
 * @return 0 on success; negative POSIX error code on error.
 */
int NintendoTEX0::Private::getMipmapInfo(void)
{
	if (!mipmap_data.empty()) {
		// Mipmap info has already been calculated.
		return 0;
	}

	// Constrain to [1, 256].
	unsigned int mipmap_count = textureHeader.mipmaps;
	assert(mipmap_count <= 256);
	mipmap_count = std::min(256U, mipmap_count);
	mipmap_count = std::max(1U, mipmap_count);

	// Set up the mipmap arrays.
	mipmaps.resize(mipmap_count);
	mipmap_data.resize(mipmap_count);

	// Mipmap 0 is the full image.
	uint32_t addr = fileHeader.section_offset;
	unsigned int width = textureHeader.width;
	unsigned int height = textureHeader.height;

	for (mipmap_data_t &mdata : mipmap_data) {
		unsigned int tiled_width, tiled_height;
		mdata.addr = addr;
		mdata.width = width;
		mdata.height = height;

		switch (textureHeader.format) {
			default:
				assert(!"Format not supported!");
				mipmap_data.clear();
				return -EINVAL;

			case GCN_PIXELFORMAT_I4:	// I4, 8x8 tiles
			//case GCN_PIXELFORMAT_CI4:	// CI4, 8x8 tiles
			case GCN_PIXELFORMAT_CMPR:	// DXT1, 2x2 blocks of 4x4 tiles
				tiled_width = ALIGN_BYTES(8, width);
				tiled_height = ALIGN_BYTES(8, height);
				mdata.size = tiled_width * tiled_height / 2U;
				break;

			case GCN_PIXELFORMAT_I8:	// I8, 8x4 tiles
			case GCN_PIXELFORMAT_IA4:	// IA4, 8x4 tiles
			//case GCN_PIXELFORMAT_CI8:	// CI8, 8x4 tiles
				tiled_width = ALIGN_BYTES(8, width);
				tiled_height = ALIGN_BYTES(4, height);
				mdata.size = tiled_width * tiled_height;
				break;

			case GCN_PIXELFORMAT_IA8:	// IA8, 4x4 tiles
			case GCN_PIXELFORMAT_RGB565:	// RGB565, 4x4 tiles
			case GCN_PIXELFORMAT_RGB5A3:	// RGB5A3, 4x4 tiles
			//case GCN_PIXELFORMAT_CI14x2:	// CI14x2, 4x4 tiles
				tiled_width = ALIGN_BYTES(4, width);
				tiled_height = ALIGN_BYTES(4, height);
				mdata.size = tiled_width * tiled_height * 2U;
				break;

			case GCN_PIXELFORMAT_RGBA8:	// RGBA8 (4x4 tiles in two cache lines; first is AR, second is GB)
				tiled_width = ALIGN_BYTES(4, width);
				tiled_height = ALIGN_BYTES(4, height);
				mdata.size = tiled_width * tiled_height * 4U;
				break;
		}

		mdata.tiled_width = static_cast<uint16_t>(tiled_width);
		mdata.tiled_height = static_cast<uint16_t>(tiled_height);

		// Next mipmap
		addr += mdata.size;
		width /= 2U;
		height /= 2U;
	}

	// Done calculating mipmaps.
	return 0;
}

/**
 * Load the image.
 * @param mip Mipmap number (0 == full image)
 * @return Image, or nullptr on error.
 */
rp_image_const_ptr NintendoTEX0::Private::loadImage(int mip)
{
	rp_image_ptr img;

	// Make sure the mipmap info is loaded.
	if (mipmap_data.empty()) {
		int ret = getMipmapInfo();
		assert(ret == 0);
		assert(!mipmap_data.empty());
		assert(mipmaps.size() == mipmap_data.size());
		if (ret != 0 || mipmap_data.empty()) {
			// Error getting the mipmap info.
			return img;
		}
	}

	assert(mip >= 0);
	assert(mip < static_cast<int>(mipmaps.size()));
	if (mip < 0 || mip >= static_cast<int>(mipmaps.size())) {
		// Invalid mipmap number.
		return img;
	}

	if (!mipmaps.empty() && mipmaps[mip] != nullptr) {
		// Image has already been loaded.
		// NOTE: Assigning to `img` for named-return-value optimization.
		img = mipmaps[mip];
		return img;
	} else if (!this->isValid || !this->file) {
		// Can't load the image.
		return img;
	}

	// TODO: Consolidate with NintendoTEX0?

	// Mipmap data for this mipmap level
	const mipmap_data_t &mdata = mipmap_data[mip];

	// Sanity check: Maximum image dimensions of 32768x32768.
	assert(mdata.width > 0);
	assert(mdata.height > 0);
	assert(mdata.width <= 32768);
	assert(mdata.height <= 32768);
	if (mdata.width <= 0 || mdata.height <= 0 ||
	    mdata.width > 32768 || mdata.height > 32768)
	{
		// Invalid image dimensions.
		return img;
	}

	if (file->size() > 128*1024*1024) {
		// Sanity check: Texture file shouldn't be more than 128 MB.
		return img;
	}

	// Read the image data.
	auto buf = aligned_uptr<uint8_t>(16, mdata.size);
	size_t size = file->seekAndRead(mdata.addr, buf.get(), mdata.size);
	if (size != mdata.size) {
		// Read error.
		return img;
	}

	// Decode the image.
	switch (textureHeader.format) {
		default:
			assert(!"Format not supported!");
			return img;

		case GCN_PIXELFORMAT_I4:	// I4, 8x8 tiles
			img = ImageDecoder::fromGcnI4(
				mdata.tiled_width, mdata.tiled_height,
				buf.get(), mdata.size);
			break;

		case GCN_PIXELFORMAT_I8:	// I8, 8x4 tiles
			img = ImageDecoder::fromGcnI8(
				mdata.tiled_width, mdata.tiled_height,
				buf.get(), mdata.size);
			break;

		case GCN_PIXELFORMAT_IA4:	// IA4, 4x8 tiles
			img = ImageDecoder::fromGcnIA4(
				mdata.tiled_width, mdata.tiled_height,
				buf.get(), mdata.size);
			break;

		case GCN_PIXELFORMAT_IA8:	// IA8, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::A8L8,
				mdata.tiled_width, mdata.tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), mdata.size);
			break;

		case GCN_PIXELFORMAT_RGB565:	// RGB565, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::RGB565,
				mdata.tiled_width, mdata.tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), mdata.size);
			break;

		case GCN_PIXELFORMAT_RGB5A3:	// RGB5A3, 4x4 tiles
			img = ImageDecoder::fromGcn16(ImageDecoder::PixelFormat::RGB5A3,
				mdata.tiled_width, mdata.tiled_height,
				reinterpret_cast<const uint16_t*>(buf.get()), mdata.size);
			break;

		case GCN_PIXELFORMAT_RGBA8:	// RGBA8 (4x4 tiles in two cache lines; first is AR, second is GB)
			img = ImageDecoder::fromGcnRGBA8(
				mdata.tiled_width, mdata.tiled_height,
				buf.get(), mdata.size);
			break;

		case GCN_PIXELFORMAT_CMPR:	// DXT1, 2x2 blocks of 4x4 tiles
			img = ImageDecoder::fromDXT1_GCN(
				mdata.tiled_width, mdata.tiled_height,
				buf.get(), mdata.size);
			break;
	}

	// Crop the image if it isn't tile-aligned.
	if (mdata.width != mdata.tiled_width || mdata.height != mdata.tiled_height) {
		img->shrink(mdata.width, mdata.height);
	}

	mipmaps[mip] = img;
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

	// TEX0 v1 and v3 both have a single section.
	// TEX0 v2 has two sections, so we can't handle it right now.
	// TODO: Find an example file and add support for v2?
	assert(d->fileHeader.version == 3 || d->fileHeader.version == 1);
	if (d->fileHeader.version != 3 && d->fileHeader.version != 1) {
		// Not TEX0 v1 or v3.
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

	// File is valid.
	d->isValid = true;

	// Cache the dimensions for the FileFormat base class.
	d->dimensions[0] = d->textureHeader.width;
	d->dimensions[1] = d->textureHeader.height;

	// Save the mipmap count.
	// TODO: Differentiate between files that have 0 vs. 1?
	d->mipmapCount = d->textureHeader.mipmaps;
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
	if (!fields) {
		return 0;
	}

	RP_D(const NintendoTEX0);
	if (!d->isValid) {
		// Unknown file type.
		return -EIO;
	}

	const int initial_count = fields->count();

	// File header is read in the constructor.
	const TEX0_FileHeader_t *const fileHeader = &d->fileHeader;
	fields->reserve(initial_count + 2);	// Maximum of 2 fields

	// TEX0 version
	fields->addField_string_numeric(C_("NintendoTEX0", "TEX0 Version"), fileHeader->version);

	// Texture name (if available)
	if (d->file && fileHeader->name_offset >= sizeof(*fileHeader) + sizeof(d->textureHeader)) {
		// Read up to 256 bytes at the name offset,
		// then trim it at the first NULL byte.
		string s_name;
		s_name.resize(256);
		size_t size = d->file->seekAndRead(fileHeader->name_offset,
			const_cast<char*>(s_name.data()), s_name.size());
		if (size > 0) {
			// Find the first NULL, then trim the string.
			size_t nul_pos = s_name.find_first_of('\0');
			if (nul_pos != string::npos) {
				// Shrink the string.
				s_name.resize(nul_pos);
				s_name.shrink_to_fit();
			}

			if (!s_name.empty()) {
				fields->addField_string(C_("NintendoTEX0", "Name"), s_name);
			}
		}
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
	// The full image is mipmap 0.
	return this->mipmap(0);
}

/**
 * Get the image for the specified mipmap.
 * Mipmap 0 is the largest image.
 * @param mip Mipmap number
 * @return Image, or nullptr on error.
 */
rp_image_const_ptr NintendoTEX0::mipmap(int mip) const
{
	RP_D(const NintendoTEX0);
	if (!d->isValid) {
		// Unknown file type.
		return {};
	}

	// Load the image.
	return const_cast<Private*>(d)->loadImage(mip);
}

} // namespace LibRpTexture
