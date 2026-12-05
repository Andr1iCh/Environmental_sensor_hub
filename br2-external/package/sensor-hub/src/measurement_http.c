#include "measurement_csv.h"
#include "measurement_zip.h"
#include "ntp_status.h"

#include <archive.h>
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
#define SECONDS_PER_MINUTE 60
#define SECONDS_PER_HOUR (60 * SECONDS_PER_MINUTE)
#define SECONDS_PER_DAY (24 * SECONDS_PER_HOUR)
#define REQUEST_TIMEOUT_SECONDS 10
#define DOWNLOAD_TIMEOUT_SECONDS 300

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

static int open_csv_archive(struct csv_file *file, int archive)
{
	char path[CSV_PATH_SIZE];

	csv_archive_path(archive, path);
	return csv_open_file(file, path);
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

static int respond_download(void)
{
	struct csv_file files[CSV_FILE_COUNT] = {0};
	struct archive *zip;
	bool have_files = false;
	bool success;

	alarm(DOWNLOAD_TIMEOUT_SECONDS);
	if (open_snapshot(files) < 0) {
		close_snapshot(files);
		return respond_error("503 Service Unavailable", "Measurements are temporarily unavailable.");
	}

	for (int index = 0; index < CSV_FILE_COUNT; index++) {
		if (files[index].stream != NULL) {
			have_files = true;
			break;
		}
	}
	if (!have_files) {
		return respond_error("404 Not Found", "No measurement CSV files are available.");
	}

	zip = open_measurement_zip(stdout);
	if (zip == NULL) {
		close_snapshot(files);
		return respond_error("500 Internal Server Error", "Could not start the ZIP download.");
	}

	send_headers("200 OK", "application/zip");
	printf("Content-Disposition: attachment; filename=\"sensor-hub-measurements.zip\"\r\n\r\n");
	success = fflush(stdout) == 0 && write_measurement_zip(zip, files);
	if (!success) {
		// leave an incomplete ZIP so a failed transfer cannot look successful
		archive_write_fail(zip);
	}
	if (archive_write_free(zip) != ARCHIVE_OK) {
		success = false;
	}
	close_snapshot(files);

	if (!success) {
		return 1;
	}
	return 0;
}

static bool find_latest(const struct csv_file *file, char latest[CSV_ROW_SIZE])
{
	struct csv_reader reader = {0};
	const char *measurement;
	off_t start;

	if (!csv_read_header(file, &reader)) {
		free(reader.line);
		return false;
	}

	// a tail window contains the last complete row without scanning the archive
	if (reader.remaining > 2 * CSV_ROW_SIZE) {
		start = file->info.st_size - 2 * CSV_ROW_SIZE;
		if (fseeko(file->stream, start, SEEK_SET) < 0) {
			free(reader.line);
			return false;
		}

		reader.remaining = file->info.st_size - start;
	}

	latest[0] = '\0';
	while ((measurement = csv_next_measurement(file, &reader)) != NULL) {
		strcpy(latest, measurement);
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

static bool archive_is_older(const struct csv_file *file, int archive, const char *from)
{
	char path[CSV_PATH_SIZE];
	char newest[UTC_TIMESTAMP_LENGTH + 1];

	if (archive == 0 || file->stream == NULL) {
		return false;
	}

	csv_archive_path(archive, path);
	return csv_archive_end(path, &file->info, newest) && strcmp(newest, from) < 0;
}

static void send_history(const struct csv_file files[CSV_FILE_COUNT],
			 const char *from, const char *until)
{
	struct csv_reader reader = {0};
	const char *measurement;

	for (int index = CSV_ARCHIVE_COUNT; index >= 0; index--) {
		if (archive_is_older(&files[index], index, from) ||
		    !csv_read_header(&files[index], &reader)) {
			continue;
		}

		while ((measurement = csv_next_measurement(&files[index], &reader)) != NULL) {
			if (strncmp(measurement, from, UTC_TIMESTAMP_LENGTH) >= 0 &&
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

	if (query != NULL && strcmp(query, "download=zip") == 0) {
		return respond_download();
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
		return respond_error("400 Bad Request", "Use range=latest, range=15m, range=1h, range=24h, range=7d or download=zip.");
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
