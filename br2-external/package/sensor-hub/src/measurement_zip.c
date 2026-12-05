#include "measurement_zip.h"

#include <archive.h>
#include <archive_entry.h>

#define ZIP_BUFFER_SIZE (16 * 1024)

struct archive *open_measurement_zip(FILE *output)
{
	struct archive *zip = archive_write_new();

	if (zip == NULL) {
		return NULL;
	}

	if (archive_write_set_format_zip(zip) != ARCHIVE_OK ||
	    archive_write_zip_set_compression_store(zip) != ARCHIVE_OK ||
	    archive_write_set_bytes_per_block(zip, 0) != ARCHIVE_OK ||
	    archive_write_open_FILE(zip, output) != ARCHIVE_OK) {
		archive_write_free(zip);
		return NULL;
	}

	return zip;
}

static bool write_csv_entry(struct archive *zip, const struct csv_file *file, int index)
{
	struct archive_entry *entry = archive_entry_new();
	char name[CSV_PATH_SIZE];
	unsigned char buffer[ZIP_BUFFER_SIZE];
	off_t remaining = file->info.st_size;
	int result;

	if (entry == NULL) {
		return false;
	}

	if (index == 0) {
		snprintf(name, sizeof(name), "sensor-hub-measurements.csv");
	} else {
		snprintf(name, sizeof(name), "sensor-hub-measurements.%d.csv", index);
	}

	archive_entry_set_pathname(entry, name);
	archive_entry_set_size(entry, remaining);
	archive_entry_set_filetype(entry, AE_IFREG);
	archive_entry_set_perm(entry, 0644);
	archive_entry_set_mtime(entry, file->info.st_mtime, 0);
	result = archive_write_header(zip, entry);
	archive_entry_free(entry);
	if (result != ARCHIVE_OK) {
		return false;
	}

	// stop at the snapshot boundary even if the daemon has appended more rows
	while (remaining > 0) {
		size_t length = sizeof(buffer);

		if (remaining < (off_t)length) {
			length = (size_t)remaining;
		}
		if (fread(buffer, 1, length, file->stream) != length ||
		    archive_write_data(zip, buffer, length) != (la_ssize_t)length) {
			return false;
		}
		remaining -= (off_t)length;
	}

	return archive_write_finish_entry(zip) == ARCHIVE_OK;
}

bool write_measurement_zip(struct archive *zip,
			   const struct csv_file files[CSV_ARCHIVE_COUNT + 1])
{
	for (int index = 0; index <= CSV_ARCHIVE_COUNT; index++) {
		if (files[index].stream != NULL && !write_csv_entry(zip, &files[index], index)) {
			return false;
		}
	}
	return true;
}
