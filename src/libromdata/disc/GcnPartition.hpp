/***************************************************************************
 * ROM Properties Page shell extension. (libromdata)                       *
 * GcnPartition.hpp: GameCube partition reader.                            *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#pragma once

#include "librpbase/disc/IPartition.hpp"
#include "librpbase/disc/IFst.hpp"

namespace LibRomData {

class GcnPartition : public LibRpBase::IPartition
{
public:
	/**
	 * Construct a GcnPartition with the specified IDiscReader.
	 *
	 * NOTE: The IDiscReader *must* remain valid while this
	 * GcnPartition is open.
	 *
	 * @param discReader IDiscReader.
	 * @param partition_offset Partition start offset.
	 */
	explicit GcnPartition(const LibRpBase::IDiscReaderPtr &discReader, off64_t partition_offset);
public:
	~GcnPartition() override;
protected:
	// NOTE: Private class must be declared before the constructor.
	class Private;
	explicit GcnPartition(GcnPartition::Private *d, const LibRpBase::IDiscReaderPtr &discReader);

private:
	typedef IPartition super;
protected:
	Private *const d_ptr;
public:
	RP_DISABLE_COPY(GcnPartition)

public:
	/** IDiscReader **/

	/**
	 * Read data from the partition.
	 * @param ptr Output data buffer.
	 * @param size Amount of data to read, in bytes.
	 * @return Number of bytes read.
	 */
	ATTR_ACCESS_SIZE(write_only, 2, 3)
	size_t read(void *ptr, size_t size) override;

	/**
	 * Set the partition position.
	 * @param pos		[in] Partition position
	 * @param whence	[in] Where to seek from
	 * @return 0 on success; -1 on error.
	 */
	int seek(off64_t pos, SeekWhence whence) override;

	/**
	 * Get the partition position.
	 * @return Partition position on success; -1 on error.
	 */
	off64_t tell(void) override;

	/**
	 * Get the data size.
	 * This size does not include the partition header,
	 * and it's adjusted to exclude hashes.
	 * @return Data size, or -1 on error.
	 */
	off64_t size(void) final;

public:
	/** IPartition **/

	/**
	 * Get the partition size.
	 * This size includes the partition header and hashes.
	 * @return Partition size, or -1 on error.
	 */
	off64_t partition_size(void) const final;

	/**
	 * Get the used partition size.
	 * This size includes the partition header and hashes,
	 * but does not include "empty" sectors.
	 * @return Used partition size, or -1 on error.
	 */
	off64_t partition_size_used(void) const override;

public:
	/** IFst wrapper functions **/

	/**
	 * Open a directory.
	 * @param path	[in] Directory path.
	 * @return IFst::Dir*, or nullptr on error.
	 */
	LibRpBase::IFst::Dir *opendir(const char *path) final;

	/**
	 * Read a directory entry.
	 * @param dirp IFst::Dir pointer.
	 * @return IFst::DirEnt, or nullptr if end of directory or on error.
	 * (TODO: Add lastError()?)
	 */
	const LibRpBase::IFst::DirEnt *readdir(LibRpBase::IFst::Dir *dirp) final;

	/**
	 * Close an opened directory.
	 * @param dirp IFst::Dir pointer.
	 * @return 0 on success; negative POSIX error code on error.
	 */
	int closedir(LibRpBase::IFst::Dir *dirp) final;

	/**
	 * Open a file. (read-only)
	 * @param filename Filename.
	 * @return IRpFile*, or nullptr on error.
	 */
	LibRpFile::IRpFilePtr open(const char *filename) final;
};

typedef std::shared_ptr<GcnPartition> GcnPartitionPtr;

} // namespace LibRomData
