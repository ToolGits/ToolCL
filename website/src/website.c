#include <kore/kore.h>
#include <kore/http.h>
#include <kore/seccomp.h>

#include "assets.h"

#include <sqlite3.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

static sqlite3 *db;


KORE_SECCOMP_FILTER("sqlite",
    KORE_SYSCALL_ALLOW(pread64),
    KORE_SYSCALL_ALLOW(pwrite64),
    KORE_SYSCALL_ALLOW(fdatasync),
    KORE_SYSCALL_ALLOW(ftruncate),
    KORE_SYSCALL_ALLOW(fchown),
);


int init(int);
int page(struct http_request *);
int api_version(struct http_request *);
int api_releases(struct http_request *);
int style_css(struct http_request *);
int downloads(struct http_request *);
int downloads_css(struct http_request *);
int changelog(struct http_request *);
int changelog_css(struct http_request *);


static int
database_exec(const char *sql)
{
        char *error = NULL;
        int rc;

        rc = sqlite3_exec(db, sql, NULL, NULL, &error);
        if (rc != SQLITE_OK) {
                kore_log(LOG_ERR, "database error: %s",
                    error != NULL ? error : "unknown error");
                sqlite3_free(error);
                return (KORE_RESULT_ERROR);
        }

        return (KORE_RESULT_OK);
}

static int
database_open(void)
{
        FILE *file;
        char *schema;
        long size;
        size_t read;
        int rc;

        kore_log(LOG_NOTICE, "database: opening SQLite");

        rc = sqlite3_open("website.db", &db);
        if (rc != SQLITE_OK) {
                kore_log(LOG_ERR, "database: sqlite3_open failed: %s",
                    db != NULL ? sqlite3_errmsg(db) : "unknown error");

                if (db != NULL) {
                        sqlite3_close(db);
                        db = NULL;
                }

                return (KORE_RESULT_ERROR);
        }

        kore_log(LOG_NOTICE, "database: SQLite opened");

        file = fopen("schema.sql", "rb");
        if (file == NULL) {
                kore_log(LOG_ERR, "database: cannot open schema.sql");
                sqlite3_close(db);
                db = NULL;
                return (KORE_RESULT_ERROR);
        }

        kore_log(LOG_NOTICE, "database: schema.sql opened");

        if (fseek(file, 0, SEEK_END) != 0) {
                kore_log(LOG_ERR, "database: fseek failed");
                fclose(file);
                sqlite3_close(db);
                db = NULL;
                return (KORE_RESULT_ERROR);
        }

        size = ftell(file);
        if (size < 0) {
                kore_log(LOG_ERR, "database: ftell failed");
                fclose(file);
                sqlite3_close(db);
                db = NULL;
                return (KORE_RESULT_ERROR);
        }

        if ((unsigned long)size > (unsigned long)((size_t)-1) - 1) {
                kore_log(LOG_ERR, "database: schema is too large");
                fclose(file);
                sqlite3_close(db);
                db = NULL;
                return (KORE_RESULT_ERROR);
        }

        rewind(file);

        kore_log(LOG_NOTICE, "database: schema size=%ld", size);

        schema = malloc((size_t)size + 1);
        if (schema == NULL) {
                kore_log(LOG_ERR, "database: malloc failed");
                fclose(file);
                sqlite3_close(db);
                db = NULL;
                return (KORE_RESULT_ERROR);
        }

        read = fread(schema, 1, (size_t)size, file);
        fclose(file);

        if (read != (size_t)size) {
                kore_log(LOG_ERR, "database: fread failed");
                free(schema);
                sqlite3_close(db);
                db = NULL;
                return (KORE_RESULT_ERROR);
        }

        schema[size] = '\0';

        kore_log(LOG_NOTICE, "database: executing schema");

        rc = database_exec(schema);
        free(schema);

        if (rc != KORE_RESULT_OK) {
                kore_log(LOG_ERR, "database: schema execution failed");
                sqlite3_close(db);
                db = NULL;
                return (KORE_RESULT_ERROR);
        }

        kore_log(LOG_NOTICE, "database: initialized successfully");

        return (KORE_RESULT_OK);
}

int
init(int state)
{
        switch (state) {
        case KORE_MODULE_LOAD:
                if (database_open() != KORE_RESULT_OK)
                        return (KORE_RESULT_ERROR);
                break;

        case KORE_MODULE_UNLOAD:
                if (db != NULL) {
                        sqlite3_close(db);
                        db = NULL;
                }
                break;

        default:
                kore_log(LOG_NOTICE, "unknown module state: %d", state);
                break;
        }

        return (KORE_RESULT_OK);
}

int
page(struct http_request *req)
{
        http_response_header(req, "content-type", "text/html; charset=utf-8");
        http_response(req, 200, asset_index_html, asset_len_index_html);

        return (KORE_RESULT_OK);
}

static int
json_append(char **json, size_t *offset, size_t *capacity,
    const char *src)
{
        size_t length;
        size_t required;
        size_t new_capacity;
        char *resized;

        if (json == NULL || offset == NULL || capacity == NULL ||
            *json == NULL || src == NULL)
                return (KORE_RESULT_ERROR);

        length = strlen(src);

        if (length > (size_t)-1 - *offset - 1)
                return (KORE_RESULT_ERROR);

        required = *offset + length + 1;

        if (required > *capacity) {
                new_capacity = *capacity;

                while (new_capacity < required) {
                        if (new_capacity > (size_t)-1 / 2)
                                return (KORE_RESULT_ERROR);

                        new_capacity *= 2;
                }

                resized = realloc(*json, new_capacity);
                if (resized == NULL)
                        return (KORE_RESULT_ERROR);

                *json = resized;
                *capacity = new_capacity;
        }

        memcpy(*json + *offset, src, length);
        *offset += length;
        (*json)[*offset] = '\0';

        return (KORE_RESULT_OK);
}

static int
json_append_json_string(char **json, size_t *offset, size_t *capacity,
    const char *src)
{
        size_t i;

        if (src == NULL)
                src = "";

        if (json_append(json, offset, capacity, "\"") !=
            KORE_RESULT_OK)
                return (KORE_RESULT_ERROR);

        for (i = 0; src[i] != '\0'; i++) {
                const char *escape = NULL;
                char character[2];

                switch (src[i]) {
                case '"':
                        escape = "\\\"";
                        break;
                case '\\':
                        escape = "\\\\";
                        break;
                case '\b':
                        escape = "\\b";
                        break;
                case '\f':
                        escape = "\\f";
                        break;
                case '\n':
                        escape = "\\n";
                        break;
                case '\r':
                        escape = "\\r";
                        break;
                case '\t':
                        escape = "\\t";
                        break;
                default:
                        if ((unsigned char)src[i] < 0x20)
                                return (KORE_RESULT_ERROR);
                        character[0] = src[i];
                        character[1] = '\0';
                        escape = character;
                        break;
                }

                if (json_append(json, offset, capacity, escape) !=
                    KORE_RESULT_OK)
                        return (KORE_RESULT_ERROR);
        }

        if (json_append(json, offset, capacity, "\"") !=
            KORE_RESULT_OK)
                return (KORE_RESULT_ERROR);

        return (KORE_RESULT_OK);
}

static int
json_escape(char *dst, size_t size, const char *src)
{
        size_t offset = 0;
        size_t i;

        if (size == 0 || src == NULL)
                return (KORE_RESULT_ERROR);

        for (i = 0; src[i] != '\0'; i++) {
                const char *escape = NULL;

                switch (src[i]) {
                case '"':  escape = "\\\""; break;
                case '\\': escape = "\\\\"; break;
                case '\b': escape = "\\b"; break;
                case '\f': escape = "\\f"; break;
                case '\n': escape = "\\n"; break;
                case '\r': escape = "\\r"; break;
                case '\t': escape = "\\t"; break;
                default:
                        if ((unsigned char)src[i] < 0x20)
                                return (KORE_RESULT_ERROR);
                        break;
                }

                if (escape != NULL) {
                        size_t length = strlen(escape);

                        if (offset + length >= size)
                                return (KORE_RESULT_ERROR);

                        memcpy(dst + offset, escape, length);
                        offset += length;
                } else {
                        if (offset + 1 >= size)
                                return (KORE_RESULT_ERROR);

                        dst[offset++] = src[i];
                }
        }

        dst[offset] = '\0';
        return (KORE_RESULT_OK);
}

int
api_version(struct http_request *req)
{
        const char *sql =
            "SELECT version, codename, channel "
            "FROM releases "
            "ORDER BY id DESC LIMIT 1";

        sqlite3_stmt *stmt = NULL;
        char json[1024];
        int rc;

        rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
        if (rc != SQLITE_OK) {
                http_response(req, 500, NULL, 0);
                return (KORE_RESULT_OK);
        }

        rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW) {
                sqlite3_finalize(stmt);
                http_response(req, 404, NULL, 0);
                return (KORE_RESULT_OK);
        }

        {
                char version[256];
                char codename[256];
                char channel[256];

                if (json_escape(version, sizeof(version),
                        (const char *)sqlite3_column_text(stmt, 0)) !=
                    KORE_RESULT_OK ||
                    json_escape(codename, sizeof(codename),
                        (const char *)sqlite3_column_text(stmt, 1)) !=
                    KORE_RESULT_OK ||
                    json_escape(channel, sizeof(channel),
                        (const char *)sqlite3_column_text(stmt, 2)) !=
                    KORE_RESULT_OK) {
                        sqlite3_finalize(stmt);
                        http_response(req, 500, NULL, 0);
                        return (KORE_RESULT_OK);
                }

                snprintf(json, sizeof(json),
                    "{\"version\":\"%s\",\"codename\":\"%s\","
                    "\"channel\":\"%s\"}",
                    version, codename, channel);
        }

        sqlite3_finalize(stmt);

        http_response_header(req, "content-type",
            "application/json; charset=utf-8");
        http_response(req, 200, json, strlen(json));

        return (KORE_RESULT_OK);
}

int
style_css(struct http_request *req)
{
        http_response_header(req, "content-type",
            "text/css; charset=utf-8");
        http_response(req, 200, asset_style_css,
            asset_len_style_css);

        return (KORE_RESULT_OK);
}

int
api_releases(struct http_request *req)
{
        const char *sql =
            "SELECT version, codename, channel, released, notes "
            "FROM releases "
            "ORDER BY id DESC";

        sqlite3_stmt *stmt = NULL;
        char *json = NULL;
        size_t capacity = 4096;
        size_t offset = 0;
        int rc;
        int first = 1;

        json = malloc(capacity);
        if (json == NULL) {
                http_response(req, 500, NULL, 0);
                return (KORE_RESULT_OK);
        }

        json[offset++] = '[';

        rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
        if (rc != SQLITE_OK) {
                free(json);
                http_response(req, 500, NULL, 0);
                return (KORE_RESULT_OK);
        }

        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
                const char *version =
                    (const char *)sqlite3_column_text(stmt, 0);
                const char *codename =
                    (const char *)sqlite3_column_text(stmt, 1);
                const char *channel =
                    (const char *)sqlite3_column_text(stmt, 2);
                const char *released =
                    (const char *)sqlite3_column_text(stmt, 3);
                const char *notes =
                    (const char *)sqlite3_column_text(stmt, 4);

                if (!first &&
                    json_append(&json, &offset, &capacity, ",") !=
                    KORE_RESULT_OK)
                        goto releases_error;

                if (json_append(&json, &offset, &capacity,
                    "{\"version\":") != KORE_RESULT_OK ||
                    json_append_json_string(&json, &offset, &capacity,
                        version) != KORE_RESULT_OK ||
                    json_append(&json, &offset, &capacity,
                        ",\"codename\":") != KORE_RESULT_OK ||
                    json_append_json_string(&json, &offset, &capacity,
                        codename) != KORE_RESULT_OK ||
                    json_append(&json, &offset, &capacity,
                        ",\"channel\":") != KORE_RESULT_OK ||
                    json_append_json_string(&json, &offset, &capacity,
                        channel) != KORE_RESULT_OK ||
                    json_append(&json, &offset, &capacity,
                        ",\"released\":") != KORE_RESULT_OK ||
                    json_append_json_string(&json, &offset, &capacity,
                        released) != KORE_RESULT_OK ||
                    json_append(&json, &offset, &capacity,
                        ",\"notes\":") != KORE_RESULT_OK ||
                    json_append_json_string(&json, &offset, &capacity,
                        notes) != KORE_RESULT_OK ||
                    json_append(&json, &offset, &capacity, "}") !=
                    KORE_RESULT_OK)
                        goto releases_error;

                first = 0;
                continue;

releases_error:
                sqlite3_finalize(stmt);
                free(json);
                http_response(req, 500, NULL, 0);
                return (KORE_RESULT_OK);
        }

        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
                free(json);
                http_response(req, 500, NULL, 0);
                return (KORE_RESULT_OK);
        }

        json[offset++] = ']';
        json[offset] = '\0';

        http_response_header(req, "content-type",
            "application/json; charset=utf-8");
        http_response(req, 200, json, offset);

        free(json);

        return (KORE_RESULT_OK);
}


int
downloads(struct http_request *req)
{
        http_response_header(req, "content-type",
            "text/html; charset=utf-8");
        http_response(req, 200, asset_downloads_html,
            asset_len_downloads_html);

        return (KORE_RESULT_OK);
}





int
downloads_css(struct http_request *req)
{
        http_response_header(req, "content-type",
            "text/css; charset=utf-8");
        http_response(req, 200, asset_downloads_css,
            asset_len_downloads_css);

        return (KORE_RESULT_OK);
}

int
changelog(struct http_request *req)
{
        http_response_header(req, "content-type",
            "text/html; charset=utf-8");

        http_response(req, 200,
            asset_changelog_html,
            asset_len_changelog_html);

        return (KORE_RESULT_OK);
}

int
changelog_css(struct http_request *req)
{
        return asset_serve_changelog_css(req);
}
