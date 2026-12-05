#include "measurement_csv.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define INDEX_PATH_SIZE (CSV_PATH_SIZE + 16)
#define INDEX_LINE_SIZE 160

void csv_archive_path(int archive, char path[CSV_PATH_SIZE])
{
	if (archive == 0) {
		snprintf(path, CSV_PATH_SIZE, "%s", DEFAULT_CSV);
	} else {
		snprintf(path, CSV_PATH_SIZE, "%s.%d", DEFAULT_CSV, archive);
	}
}

int csv_open_file(struct csv_file *file, const char *path)
{
	int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);

	if (fd < 0) {
		if (errno == ENOENT) {
			return 0;
		}
		return -1;
	}

	if (fstat(fd, &file->info) < 0 || !S_ISREG(file->info.st_mode)) {
		close(fd);
		return -1;
	}

	file->stream = fdopen(fd, "r");
	if (file->stream == NULL) {
		close(fd);
		return -1;
	}
	return 0;
}

static ssize_t read_row(const struct csv_file *file, struct csv_reader *reader)
{
	ssize_t length;

	if (reader->remaining <= 0) {
		return -1;
	}

	// getline counts zero bytes, and the snapshot limit excludes later appends
	length = getline(&reader->line, &reader->capacity, file->stream);
	if (length < 0 || length > reader->remaining) {
		return -1;
	}
	reader->remaining -= length;
	return length;
}

bool csv_read_header(const struct csv_file *file, struct csv_reader *reader)
{
	reader->remaining = file->info.st_size;
	return file->stream != NULL &&
	       read_row(file, reader) == sizeof(CSV_HEADER) - 1 &&
	       memcmp(reader->line, CSV_HEADER, sizeof(CSV_HEADER) - 1) == 0;
}

static bool valid_timestamp(const char *timestamp)
{
	const char pattern[] = "0000-00-00T00:00:00Z";

	for (size_t index = 0; index < UTC_TIMESTAMP_LENGTH; index++) {
		if (pattern[index] == '0') {
			if (timestamp[index] < '0' || timestamp[index] > '9') {
				return false;
			}
		} else if (timestamp[index] != pattern[index]) {
			return false;
		}
	}
	return true;
}

static bool valid_columns(const char *begin, const char *end)
{
	int commas = 0;

	for (const char *byte = begin; byte < end; byte++) {
		if (*byte == '\0') {
			return false;
		}
		if (*byte == ',') {
			commas++;
		}
	}
	return commas == 4;
}

static const char *get_measurement(const char *line, size_t length)
{
	if (length <= UTC_TIMESTAMP_LENGTH + 1 || line[length - 1] != '\n') {
		return NULL;
	}

	// an interrupted write can leave bytes before the first complete record
	const char *end = line + length;
	if (length >= CSV_ROW_SIZE) {
		line = end - CSV_ROW_SIZE + 1;
	}
	for (const char *row = line; end - row > UTC_TIMESTAMP_LENGTH + 1; row++) {
		if (row[UTC_TIMESTAMP_LENGTH - 1] == 'Z' &&
		    row[UTC_TIMESTAMP_LENGTH] == ',' &&
		    valid_timestamp(row) && valid_columns(row + UTC_TIMESTAMP_LENGTH, end)) {
			return row;
		}
	}
	return NULL;
}

const char *csv_next_measurement(const struct csv_file *file, struct csv_reader *reader)
{
	ssize_t length;

	while ((length = read_row(file, reader)) >= 0) {
		const char *measurement = get_measurement(reader->line, length);
		if (measurement != NULL) {
			return measurement;
		}
	}
	return NULL;
}

static int index_identity(char *buffer, size_t size, const struct stat *info)
{
	return snprintf(buffer, size, "v1 %ju %ju %jd %jd %ld ",
			(uintmax_t)info->st_dev, (uintmax_t)info->st_ino,
			(intmax_t)info->st_size, (intmax_t)info->st_mtim.tv_sec,
			info->st_mtim.tv_nsec);
}

bool csv_archive_end(const char *path, const struct stat *info,
		     char timestamp[UTC_TIMESTAMP_LENGTH + 1])
{
	char index_path[INDEX_PATH_SIZE];
	char expected[INDEX_LINE_SIZE];
	char line[INDEX_LINE_SIZE];
	ssize_t length;
	int identity_length;
	struct stat index_info;

	snprintf(index_path, sizeof(index_path), "%s.end", path);
	int fd = open(index_path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0) {
		return false;
	}
	if (fstat(fd, &index_info) < 0 || !S_ISREG(index_info.st_mode)) {
		close(fd);
		return false;
	}
	length = read(fd, line, sizeof(line));
	close(fd);

	// a stale or incomplete index cannot exclude an archive from a response
	identity_length = index_identity(expected, sizeof(expected), info);
	if (identity_length <= 0 || length != index_info.st_size ||
	    length != identity_length + UTC_TIMESTAMP_LENGTH + 1 || length >= (ssize_t)sizeof(line) ||
	    memcmp(line, expected, identity_length) != 0 || line[length - 1] != '\n' ||
	    !valid_timestamp(line + identity_length)) {
		return false;
	}
	memcpy(timestamp, line + identity_length, UTC_TIMESTAMP_LENGTH);
	timestamp[UTC_TIMESTAMP_LENGTH] = '\0';
	return true;
}

static void save_archive_end(const char *path, const struct stat *info, const char *timestamp)
{
	char index_path[INDEX_PATH_SIZE];
	char temporary_path[INDEX_PATH_SIZE];
	char line[INDEX_LINE_SIZE];
	int length;
	int fd;
	ssize_t written;
	int closed;

	length = index_identity(line, sizeof(line), info);
	if (length <= 0 || length + UTC_TIMESTAMP_LENGTH + 1 >= (int)sizeof(line)) {
		return;
	}
	memcpy(line + length, timestamp, UTC_TIMESTAMP_LENGTH);
	length += UTC_TIMESTAMP_LENGTH;
	line[length++] = '\n';

	snprintf(index_path, sizeof(index_path), "%s.end", path);
	snprintf(temporary_path, sizeof(temporary_path), "%s.end.tmp", path);
	fd = open(temporary_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0644);
	if (fd < 0) {
		return;
	}
	if (fchmod(fd, 0644) < 0) {
		close(fd);
		unlink(temporary_path);
		return;
	}

	written = write(fd, line, length);
	closed = close(fd);
	if (written != length || closed < 0 || rename(temporary_path, index_path) < 0) {
		unlink(temporary_path);
	}
}

void csv_index_archive(int archive)
{
	char path[CSV_PATH_SIZE];
	char newest[UTC_TIMESTAMP_LENGTH + 1] = "";
	struct csv_file file = {0};
	struct csv_reader reader = {0};
	const char *measurement;

	csv_archive_path(archive, path);
	if (csv_open_file(&file, path) < 0 || file.stream == NULL) {
		return;
	}
	if (!csv_archive_end(path, &file.info, newest) && csv_read_header(&file, &reader)) {
		// the last row is not necessarily the newest after an NTP clock step
		while ((measurement = csv_next_measurement(&file, &reader)) != NULL) {
			if (strncmp(measurement, newest, UTC_TIMESTAMP_LENGTH) > 0) {
				memcpy(newest, measurement, UTC_TIMESTAMP_LENGTH);
			}
		}
		if (newest[0] != '\0' && reader.remaining == 0 && !ferror(file.stream)) {
			save_archive_end(path, &file.info, newest);
		}
	}
	free(reader.line);
	fclose(file.stream);
}

void csv_move_archive_index(const char *source, const char *destination)
{
	char source_index[INDEX_PATH_SIZE];
	char destination_index[INDEX_PATH_SIZE];

	snprintf(source_index, sizeof(source_index), "%s.end", source);
	snprintf(destination_index, sizeof(destination_index), "%s.end", destination);
	rename(source_index, destination_index);
}
