#include "measurement_csv.h"
#include "ntp_status.h"

#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>

#define CSV_FILE_COUNT (CSV_ARCHIVE_COUNT + 1)
#define CSV_ROW_SIZE 400
#define UTC_TIMESTAMP_LENGTH 20
#define SECONDS_PER_MINUTE 60
#define SECONDS_PER_HOUR (60 * SECONDS_PER_MINUTE)
#define SECONDS_PER_DAY (24 * SECONDS_PER_HOUR)
#define REQUEST_TIMEOUT_SECONDS 10

struct csv_file {
	FILE *stream;
	off_t size;
};

struct csv_reader {
	char *line;
	size_t capacity;
	off_t remaining;
};

static const char *ntp_status(void)
{
	if (access(NTP_READY_FILE, F_OK) == 0) {
		return "synchronized";
	}

	if (access(NTP_TIMEOUT_FILE, F_OK) == 0) {
		return "timeout";
	}

	return "pending";
}

static void send_headers(const char *status, const char *content_type)
{
	printf("Status: %s\r\n", status);
	printf("Content-Type: %s\r\n", content_type);
	printf("Cache-Control: no-store\r\n");
	printf("X-Sensor-Hub-NTP: %s\r\n", ntp_status());
	printf("X-Content-Type-Options: nosniff\r\n");
}

static int respond_error(const char *status, const char *message)
{
	send_headers(status, "text/plain; charset=utf-8");
	printf("\r\n%s\n", message);
	return 0;
}

static int open_csv_file(struct csv_file *file, const char *path)
{
	struct stat info;
	int fd;

	fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
	if (fd < 0) {
		if (errno == ENOENT) {
			return 0;
		}
		return -1;
	}

	if (fstat(fd, &info) < 0 || !S_ISREG(info.st_mode)) {
		close(fd);
		return -1;
	}

	file->stream = fdopen(fd, "r");
	if (file->stream == NULL) {
		close(fd);
		return -1;
	}

	file->size = info.st_size;
	return 0;
}

static int open_csv_archive(struct csv_file *file, int archive)
{
	char path[sizeof(DEFAULT_CSV) + 16];

	if (archive == 0) {
		return open_csv_file(file, DEFAULT_CSV);
	}

	snprintf(path, sizeof(path), "%s.%d", DEFAULT_CSV, archive);
	return open_csv_file(file, path);
}

static int open_snapshot(struct csv_file files[CSV_FILE_COUNT])
{
	int lock_fd;
	int result;

	lock_fd = open(CSV_LOCK_PATH, O_RDONLY | O_CLOEXEC);
	if (lock_fd < 0) {
		return -1;
	}

	if (flock(lock_fd, LOCK_SH | LOCK_NB) < 0) {
		close(lock_fd);
		return -1;
	}

	// hold the rotation lock only while opening files and capturing their sizes
	result = 0;
	for (int archive = 0; result == 0 && archive < CSV_FILE_COUNT; archive++) {
		result = open_csv_archive(&files[archive], archive);
	}

	close(lock_fd);
	return result;
}

static void close_snapshot(struct csv_file files[CSV_FILE_COUNT])
{
	for (int index = 0; index < CSV_FILE_COUNT; index++) {
		if (files[index].stream != NULL) {
			fclose(files[index].stream);
		}
	}
}

static ssize_t read_row(FILE *stream, struct csv_reader *reader)
{
	ssize_t length;

	if (reader->remaining <= 0) {
		return -1;
	}

	// getline counts bytes even when the file contains a zero-filled gap
	length = getline(&reader->line, &reader->capacity, stream);
	if (length < 0 || length > reader->remaining) {
		return -1;
	}

	// the active CSV can grow after the snapshot has been opened
	reader->remaining -= length;
	return length;
}

static const char *get_measurement(const char *row, size_t length)
{
	// a complete row may follow the zero-filled gap on the same line
	while (length > 0 && row[0] == '\0') {
		row++;
		length--;
	}

	if (length <= UTC_TIMESTAMP_LENGTH + 1 || length >= CSV_ROW_SIZE ||
	    row[UTC_TIMESTAMP_LENGTH - 1] != 'Z' || row[UTC_TIMESTAMP_LENGTH] != ',' ||
	    row[length - 1] != '\n' || memchr(row, '\0', length) != NULL) {
		return NULL;
	}

	return row;
}

static bool read_header(const struct csv_file *file, struct csv_reader *reader)
{
	reader->remaining = file->size;
	return file->stream != NULL &&
	       read_row(file->stream, reader) == sizeof(CSV_HEADER) - 1 &&
	       memcmp(reader->line, CSV_HEADER, sizeof(CSV_HEADER) - 1) == 0;
}

static bool find_latest(const struct csv_file *file, char latest[CSV_ROW_SIZE])
{
	struct csv_reader reader = {0};
	ssize_t length;
	off_t start;

	if (!read_header(file, &reader)) {
		free(reader.line);
		return false;
	}

	// a tail window contains the last complete row without scanning the archive
	if (reader.remaining > 2 * CSV_ROW_SIZE) {
		start = file->size - 2 * CSV_ROW_SIZE;
		if (fseeko(file->stream, start - 1, SEEK_SET) < 0) {
			free(reader.line);
			return false;
		}

		reader.remaining = file->size - start;
		int previous_byte = fgetc(file->stream);
		if (previous_byte != '\n' && previous_byte != '\0') {
			read_row(file->stream, &reader);
		}
	}

	latest[0] = '\0';
	while ((length = read_row(file->stream, &reader)) >= 0) {
		const char *measurement = get_measurement(reader.line, length);
		if (measurement != NULL) {
			strcpy(latest, measurement);
		}
	}

	free(reader.line);
	return latest[0] != '\0';
}

static int read_latest(char latest[CSV_ROW_SIZE])
{
	struct csv_file file;
	bool found;

	// an open file survives rotation, and find_latest ignores an incomplete row
	for (int index = 0; index < CSV_FILE_COUNT; index++) {
		file = (struct csv_file){0};
		if (open_csv_archive(&file, index) < 0) {
			return -1;
		}
		if (file.stream == NULL) {
			continue;
		}

		found = find_latest(&file, latest);
		fclose(file.stream);
		if (found) {
			return 1;
		}
	}

	return 0;
}

static int respond_latest(void)
{
	char latest[CSV_ROW_SIZE];
	int result = read_latest(latest);

	if (result < 0) {
		return respond_error("503 Service Unavailable", "Measurements are temporarily unavailable.");
	}

	send_headers("200 OK", "text/csv; charset=utf-8");
	printf("\r\n%s", CSV_HEADER);
	if (result > 0) {
		fputs(latest, stdout);
	}

	return 0;
}

static void send_history(const struct csv_file files[CSV_FILE_COUNT],
			 const char *from, const char *until)
{
	struct csv_reader reader = {0};
	ssize_t length;

	for (int index = CSV_ARCHIVE_COUNT; index >= 0; index--) {
		if (!read_header(&files[index], &reader)) {
			continue;
		}

		while ((length = read_row(files[index].stream, &reader)) >= 0) {
			const char *measurement = get_measurement(reader.line, length);
			if (measurement != NULL &&
			    strncmp(measurement, from, UTC_TIMESTAMP_LENGTH) >= 0 &&
			    strncmp(measurement, until, UTC_TIMESTAMP_LENGTH) <= 0) {
				fputs(measurement, stdout);
			}
		}
	}

	free(reader.line);
}

static bool format_utc(time_t value, char timestamp[UTC_TIMESTAMP_LENGTH + 1])
{
	struct tm utc;

	return gmtime_r(&value, &utc) != NULL &&
	       strftime(timestamp, UTC_TIMESTAMP_LENGTH + 1, "%Y-%m-%dT%H:%M:%SZ", &utc)
	       == UTC_TIMESTAMP_LENGTH;
}

int main(void)
{
	struct csv_file files[CSV_FILE_COUNT] = {0};
	const char *method = getenv("REQUEST_METHOD");
	const char *query = getenv("QUERY_STRING");
	char from[UTC_TIMESTAMP_LENGTH + 1];
	char until[UTC_TIMESTAMP_LENGTH + 1];
	time_t range_seconds;
	time_t now;

	if (method == NULL || strcmp(method, "GET") != 0) {
		send_headers("405 Method Not Allowed", "text/plain; charset=utf-8");
		printf("Allow: GET\r\n\r\nUse GET.\n");
		return 0;
	}

	if (query == NULL || *query == '\0' || strcmp(query, "range=latest") == 0) {
		range_seconds = 0;
	} else if (strcmp(query, "range=15m") == 0) {
		range_seconds = 15 * SECONDS_PER_MINUTE;
	} else if (strcmp(query, "range=1h") == 0) {
		range_seconds = SECONDS_PER_HOUR;
	} else if (strcmp(query, "range=24h") == 0) {
		range_seconds = SECONDS_PER_DAY;
	} else if (strcmp(query, "range=7d") == 0) {
		range_seconds = 7 * SECONDS_PER_DAY;
	} else {
		return respond_error("400 Bad Request", "Use range=latest, range=15m, range=1h, range=24h or range=7d.");
	}

	if (range_seconds > 0) {
		now = time(NULL);
		if (now == (time_t)-1 || !format_utc(now, until) ||
		    !format_utc(now - range_seconds, from)) {
			return respond_error("503 Service Unavailable", "Could not determine the measurement range.");
		}
	}

	alarm(REQUEST_TIMEOUT_SECONDS);
	if (range_seconds == 0) {
		return respond_latest();
	}

	if (open_snapshot(files) < 0) {
		close_snapshot(files);
		return respond_error("503 Service Unavailable", "Measurements are temporarily unavailable.");
	}

	send_headers("200 OK", "text/csv; charset=utf-8");
	printf("X-Sensor-Hub-History-End: %s\r\n", until);
	printf("\r\n%s", CSV_HEADER);

	send_history(files, from, until);

	close_snapshot(files);
	return 0;
}
