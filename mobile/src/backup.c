#include "backup.h"

#include <SDL3/SDL.h>
#include <monocypher.h>
#include <sqlite3.h>

#if defined(_WIN32)
#include <windows.h>
#include <bcrypt.h>
#elif defined(__APPLE__) || defined(__ANDROID__) || defined(__OpenBSD__) || defined(__FreeBSD__)
#include <stdlib.h> /* arc4random_buf */
#else
#include <sys/random.h>
#endif

#define HEADER_LEN 72
#define CHUNK (64 * 1024)
#define KDF_KIB (64 * 1024)  /* Argon2id: 64 MiB, 3 passes: about a second on a phone */
#define KDF_PASSES 3
#define KDF_MAX_KIB (512 * 1024)
#define KDF_MAX_PASSES 16
#define MAX_NAME 512

static const char MAGIC[16] = "MYFILESBACKUP\0\0";

static void fail(char *err, size_t cap, const char *fmt, ...)
{
    if (!err || !cap || err[0]) return; /* keep the first error */
    va_list ap;
    va_start(ap, fmt);
    SDL_vsnprintf(err, cap, fmt, ap);
    va_end(ap);
}

static bool secure_random(uint8_t *buf, size_t n)
{
#if defined(_WIN32)
    return BCryptGenRandom(NULL, buf, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#elif defined(__APPLE__) || defined(__ANDROID__) || defined(__OpenBSD__) || defined(__FreeBSD__)
    arc4random_buf(buf, n);
    return true;
#else
    return getentropy(buf, n) == 0; /* n <= 256 */
#endif
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static bool derive_key(uint8_t key[32], const char *passphrase, const uint8_t salt[16], uint32_t kib, uint32_t passes)
{
    void *work = SDL_malloc((size_t)kib * 1024);
    if (!work) return false;
    crypto_argon2_config cfg = {CRYPTO_ARGON2_ID, kib, passes, 1};
    crypto_argon2_inputs in = {(const uint8_t *)passphrase, salt, (uint32_t)SDL_strlen(passphrase), 16};
    crypto_argon2(key, 32, work, cfg, in, crypto_argon2_no_extras);
    SDL_free(work);
    return true;
}

/* ---- encrypted stream ----------------------------------------------------------------------- */

typedef struct {
    SDL_IOStream *io;
    crypto_aead_ctx ctx;
    uint8_t ad[HEADER_LEN + 1];
    uint8_t *plain, *cipher;  /* CHUNK each */
    size_t len;               /* writer: bytes buffered; reader: bytes available */
    size_t pos;               /* reader: next byte */
    bool last;                /* reader: the last chunk has been read */
    bool ok;
} Stream;

static bool stream_alloc(Stream *s)
{
    s->plain = SDL_malloc(CHUNK);
    s->cipher = SDL_malloc(CHUNK);
    s->ok = s->plain && s->cipher;
    return s->ok;
}

static void stream_free(Stream *s)
{
    crypto_wipe(&s->ctx, sizeof s->ctx);
    if (s->plain) crypto_wipe(s->plain, CHUNK);
    SDL_free(s->plain);
    SDL_free(s->cipher);
}

static bool enc_flush(Stream *s, bool last)
{
    if (!s->ok) return false;
    uint8_t frame[5 + 16];
    frame[0] = last ? 1 : 0;
    put32(frame + 1, (uint32_t)s->len);
    s->ad[HEADER_LEN] = frame[0];
    crypto_aead_write(&s->ctx, s->cipher, frame + 5, s->ad, sizeof s->ad, s->plain, s->len);
    s->ok = SDL_WriteIO(s->io, frame, sizeof frame) == sizeof frame &&
            (s->len == 0 || SDL_WriteIO(s->io, s->cipher, s->len) == s->len);
    s->len = 0;
    return s->ok;
}

static bool enc_write(Stream *s, const void *data, size_t n)
{
    const uint8_t *p = data;
    while (n > 0 && s->ok) {
        size_t take = CHUNK - s->len < n ? CHUNK - s->len : n;
        SDL_memcpy(s->plain + s->len, p, take);
        s->len += take;
        p += take;
        n -= take;
        if (s->len == CHUNK) enc_flush(s, false);
    }
    return s->ok;
}

/* Reads and authenticates the next chunk. */
static bool dec_next(Stream *s, char *err, size_t errcap)
{
    uint8_t frame[5 + 16];
    if (SDL_ReadIO(s->io, frame, sizeof frame) != sizeof frame) {
        fail(err, errcap, "The backup file is incomplete");
        return s->ok = false;
    }
    uint32_t len = get32(frame + 1);
    if (frame[0] > 1 || len > CHUNK || SDL_ReadIO(s->io, s->cipher, len) != len) {
        fail(err, errcap, "The backup file is incomplete or damaged");
        return s->ok = false;
    }
    s->ad[HEADER_LEN] = frame[0];
    if (crypto_aead_read(&s->ctx, s->plain, frame + 5, s->ad, sizeof s->ad, s->cipher, len) != 0) {
        fail(err, errcap, "Wrong passphrase, or the backup file is damaged");
        return s->ok = false;
    }
    s->len = len;
    s->pos = 0;
    s->last = frame[0] == 1;
    return true;
}

static bool dec_read(Stream *s, void *out, size_t n, char *err, size_t errcap)
{
    uint8_t *p = out;
    while (n > 0) {
        if (!s->ok) return false;
        if (s->pos == s->len) {
            if (s->last) {
                fail(err, errcap, "The backup file is damaged (ends early)");
                return s->ok = false;
            }
            if (!dec_next(s, err, errcap)) return false;
            continue;
        }
        size_t take = s->len - s->pos < n ? s->len - s->pos : n;
        if (p) SDL_memcpy(p, s->plain + s->pos, take), p += take;
        s->pos += take;
        n -= take;
    }
    return true;
}

/* ---- create --------------------------------------------------------------------------------- */

static bool put_entry_header(Stream *s, const char *name, uint64_t size)
{
    uint8_t h[3];
    size_t nl = SDL_strlen(name);
    h[0] = 'F';
    h[1] = (uint8_t)nl;
    h[2] = (uint8_t)(nl >> 8);
    uint8_t sz[8];
    for (int i = 0; i < 8; i++) sz[i] = (uint8_t)(size >> (8 * i));
    return enc_write(s, h, 3) && enc_write(s, name, nl) && enc_write(s, sz, 8);
}

static bool put_file(Stream *s, const char *name, const char *path, uint8_t *buf, char *err, size_t errcap)
{
    SDL_IOStream *in = SDL_IOFromFile(path, "rb");
    if (!in) {
        fail(err, errcap, "Cannot read %s", path);
        return false;
    }
    Sint64 size = SDL_GetIOSize(in);
    bool ok = size >= 0 && put_entry_header(s, name, (uint64_t)size);
    Sint64 left = size;
    while (ok && left > 0) {
        size_t got = SDL_ReadIO(in, buf, CHUNK);
        if (got == 0) break;
        ok = enc_write(s, buf, got);
        left -= (Sint64)got;
    }
    if (ok && left != 0) fail(err, errcap, "%s changed while it was being backed up", path), ok = false;
    SDL_CloseIO(in);
    return ok;
}

static int count_rows(sqlite3 *db, const char *sql)
{
    sqlite3_stmt *st = NULL;
    int n = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_int(st, 0);
    sqlite3_finalize(st);
    return n;
}

bool backup_create(const char *db_path, const char *pages_dir, const char *tmp_dir, const char *out_path,
                   const char *passphrase, BackupStats *stats, char *err, size_t errcap)
{
    if (err && errcap) err[0] = '\0';
    BackupStats tmp_stats;
    if (!stats) stats = &tmp_stats;
    SDL_zerop(stats);
    if (SDL_strlen(passphrase) < BACKUP_MIN_PASSPHRASE) {
        fail(err, errcap, "Use a passphrase of at least %d characters", BACKUP_MIN_PASSPHRASE);
        return false;
    }

    /* 1. A consistent snapshot of the database, without sign-in details. */
    char snap[1200];
    SDL_snprintf(snap, sizeof snap, "%sbackup-snapshot.db", tmp_dir);
    SDL_RemovePath(snap);
    sqlite3 *db = NULL, *sdb = NULL;
    bool ok = false;
    Stream s = {0};
    uint8_t *buf = NULL;
    sqlite3_stmt *st = NULL;
    if (sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
        fail(err, errcap, "Cannot open the database");
        goto done;
    }
    sqlite3_busy_timeout(db, 10000);
    if (sqlite3_prepare_v2(db, "VACUUM INTO ?1", -1, &st, NULL) != SQLITE_OK) goto sqlfail;
    sqlite3_bind_text(st, 1, snap, -1, SQLITE_STATIC);
    if (sqlite3_step(st) != SQLITE_DONE) goto sqlfail;
    sqlite3_finalize(st);
    st = NULL;
    if (sqlite3_open(snap, &sdb) != SQLITE_OK ||
        sqlite3_exec(sdb, "DELETE FROM meta; VACUUM;", NULL, NULL, NULL) != SQLITE_OK) {
        fail(err, errcap, "Cannot prepare the database snapshot");
        goto done;
    }
    stats->folders = count_rows(sdb, "SELECT count(*) FROM folders WHERE deleted = 0");
    stats->documents = count_rows(sdb, "SELECT count(*) FROM documents WHERE deleted = 0");
    stats->pages = count_rows(sdb, "SELECT count(*) FROM pages WHERE deleted = 0");

    /* 2. Header and key. */
    uint8_t header[HEADER_LEN] = {0};
    SDL_memcpy(header, MAGIC, 16);
    put32(header + 16, 1);
    put32(header + 20, KDF_KIB);
    put32(header + 24, KDF_PASSES);
    if (!secure_random(header + 32, 16 + 24)) {
        fail(err, errcap, "No secure random numbers available");
        goto done;
    }
    uint8_t key[32];
    if (!derive_key(key, passphrase, header + 32, KDF_KIB, KDF_PASSES)) {
        fail(err, errcap, "Not enough memory to derive the key");
        goto done;
    }
    crypto_aead_init_x(&s.ctx, key, header + 48);
    crypto_wipe(key, sizeof key);
    SDL_memcpy(s.ad, header, HEADER_LEN);

    char partial[1200];
    SDL_snprintf(partial, sizeof partial, "%s.part", out_path);
    s.io = SDL_IOFromFile(partial, "wb");
    buf = SDL_malloc(CHUNK);
    if (!s.io || !buf || !stream_alloc(&s)) {
        fail(err, errcap, "Cannot write the backup file");
        goto done;
    }
    if (SDL_WriteIO(s.io, header, HEADER_LEN) != HEADER_LEN) s.ok = false;

    /* 3. Entries: the snapshot, then each scan image the snapshot refers to. */
    sqlite3_close(sdb);
    sdb = NULL;
    if (!put_file(&s, "myfiles.db", snap, buf, err, errcap)) goto done;
    if (sqlite3_open_v2(snap, &sdb, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK ||
        sqlite3_prepare_v2(sdb, "SELECT DISTINCT image_file FROM pages WHERE deleted = 0 AND image_file <> ''", -1, &st, NULL) != SQLITE_OK) {
        fail(err, errcap, "Cannot read the database snapshot");
        goto done;
    }
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *file = (const char *)sqlite3_column_text(st, 0);
        char path[1200], name[MAX_NAME];
        SDL_snprintf(path, sizeof path, "%s%s", pages_dir, file);
        if (!SDL_GetPathInfo(path, NULL)) continue; /* listed but not on this phone */
        SDL_snprintf(name, sizeof name, "pages/%s", file);
        if (!put_file(&s, name, path, buf, err, errcap)) goto done;
        stats->images++;
    }
    uint8_t end = 'E';
    if (!enc_write(&s, &end, 1) || !enc_flush(&s, true)) {
        fail(err, errcap, "Cannot write the backup file (is the phone full?)");
        goto done;
    }
    if (!SDL_CloseIO(s.io)) {
        s.io = NULL;
        fail(err, errcap, "Cannot write the backup file (is the phone full?)");
        goto done;
    }
    s.io = NULL;
    SDL_RemovePath(out_path);
    ok = SDL_RenamePath(partial, out_path);
    if (!ok) fail(err, errcap, "Cannot save the backup file");
    goto done;

sqlfail:
    fail(err, errcap, "Database snapshot failed: %s", sqlite3_errmsg(db));
done:
    sqlite3_finalize(st);
    sqlite3_close(sdb);
    sqlite3_close(db);
    if (s.io) {
        SDL_CloseIO(s.io);
        char partial2[1200];
        SDL_snprintf(partial2, sizeof partial2, "%s.part", out_path);
        SDL_RemovePath(partial2);
    }
    stream_free(&s);
    SDL_free(buf);
    SDL_RemovePath(snap);
    return ok;
}

/* ---- restore -------------------------------------------------------------------------------- */

/* Scan image names come from the backup: accept plain file names only. */
static bool safe_page_name(const char *name)
{
    if (!name[0] || name[0] == '.') return false;
    for (const char *p = name; *p; p++)
        if (*p == '/' || *p == '\\' || *p == ':' || (unsigned char)*p < 32) return false;
    return true;
}

static bool copy_out(Stream *s, uint64_t size, const char *path, char *err, size_t errcap)
{
    SDL_IOStream *out = path ? SDL_IOFromFile(path, "wb") : NULL;
    if (path && !out) {
        fail(err, errcap, "Cannot write %s", path);
        return false;
    }
    bool ok = true;
    uint8_t tmp[16384];
    while (ok && size > 0) {
        size_t take = size < sizeof tmp ? (size_t)size : sizeof tmp;
        ok = dec_read(s, tmp, take, err, errcap) && (!out || SDL_WriteIO(out, tmp, take) == take);
        size -= take;
    }
    if (out && !SDL_CloseIO(out)) ok = false;
    if (!ok) fail(err, errcap, "Cannot write %s (is the phone full?)", path ? path : "the backup");
    return ok;
}

/* Merge rule, as for sync: the newer edit wins. Imported rows are marked dirty so they sync. */
static const char *MERGE_SQL[] = {
    "INSERT INTO folders(id, file_number, title, location, notes, created_at, updated_at, deleted, dirty)"
    " SELECT id, file_number, title, location, notes, created_at, updated_at, deleted, 1 FROM b.folders WHERE true"
    " ON CONFLICT(id) DO UPDATE SET file_number = excluded.file_number, title = excluded.title,"
    "  location = excluded.location, notes = excluded.notes, created_at = excluded.created_at,"
    "  updated_at = excluded.updated_at, deleted = excluded.deleted, dirty = 1"
    " WHERE excluded.updated_at > folders.updated_at",
    "INSERT INTO documents(id, folder_id, title, tags, doc_date, ocr_text, created_at, updated_at, deleted, dirty)"
    " SELECT id, folder_id, title, tags, doc_date, ocr_text, created_at, updated_at, deleted, 1 FROM b.documents WHERE true"
    " ON CONFLICT(id) DO UPDATE SET folder_id = excluded.folder_id, title = excluded.title, tags = excluded.tags,"
    "  doc_date = excluded.doc_date, ocr_text = excluded.ocr_text, created_at = excluded.created_at,"
    "  updated_at = excluded.updated_at, deleted = excluded.deleted, dirty = 1"
    " WHERE excluded.updated_at > documents.updated_at",
    /* has_image says the sync server has the image; for imported pages that is not known yet. */
    "INSERT INTO pages(id, document_id, page_no, ocr_text, width, height, image_file, has_image, created_at, updated_at, deleted, dirty)"
    " SELECT id, document_id, page_no, ocr_text, width, height, image_file, 0, created_at, updated_at, deleted, 1 FROM b.pages WHERE true"
    " ON CONFLICT(id) DO UPDATE SET document_id = excluded.document_id, page_no = excluded.page_no,"
    "  ocr_text = excluded.ocr_text, width = excluded.width, height = excluded.height,"
    "  created_at = excluded.created_at, updated_at = excluded.updated_at, deleted = excluded.deleted, dirty = 1"
    " WHERE excluded.updated_at > pages.updated_at",
};

bool backup_restore(const char *db_path, const char *pages_dir, const char *tmp_dir, const char *in_path,
                    const char *passphrase, BackupStats *stats, char *err, size_t errcap)
{
    if (err && errcap) err[0] = '\0';
    BackupStats tmp_stats;
    if (!stats) stats = &tmp_stats;
    SDL_zerop(stats);

    char snap[1200], staged[1200];
    SDL_snprintf(snap, sizeof snap, "%srestore-snapshot.db", tmp_dir);
    SDL_snprintf(staged, sizeof staged, "%srestore-pages/", tmp_dir);
    SDL_RemovePath(snap);
    SDL_CreateDirectory(staged);

    bool ok = false, have_db = false;
    Stream s = {0};
    sqlite3 *db = NULL;
    char **names = NULL;
    int nnames = 0, capnames = 0;

    s.io = SDL_IOFromFile(in_path, "rb");
    uint8_t header[HEADER_LEN];
    if (!s.io || SDL_ReadIO(s.io, header, HEADER_LEN) != HEADER_LEN || SDL_memcmp(header, MAGIC, 16) != 0) {
        fail(err, errcap, "This is not a MyFiles backup");
        goto done;
    }
    uint32_t version = get32(header + 16), kib = get32(header + 20), passes = get32(header + 24);
    if (version != 1) {
        fail(err, errcap, "This backup was made by a newer MyFiles; update the app first");
        goto done;
    }
    if (kib < 8 || kib > KDF_MAX_KIB || passes < 1 || passes > KDF_MAX_PASSES) {
        fail(err, errcap, "The backup file is damaged");
        goto done;
    }
    uint8_t key[32];
    if (!derive_key(key, passphrase, header + 32, kib, passes)) {
        fail(err, errcap, "Not enough memory to derive the key");
        goto done;
    }
    crypto_aead_init_x(&s.ctx, key, header + 48);
    crypto_wipe(key, sizeof key);
    SDL_memcpy(s.ad, header, HEADER_LEN);
    if (!stream_alloc(&s) || !dec_next(&s, err, errcap)) goto done;

    /* Unpack: the database snapshot to tmp, scans to a staging folder. Every byte is authenticated
     * before it is written, but nothing is merged until the whole file has been read. */
    for (;;) {
        uint8_t type;
        if (!dec_read(&s, &type, 1, err, errcap)) goto done;
        if (type == 'E') break;
        uint8_t h[2], sz[8];
        char name[MAX_NAME];
        if (type != 'F' || !dec_read(&s, h, 2, err, errcap)) goto damaged;
        size_t nl = (size_t)h[0] | (size_t)h[1] << 8;
        if (nl == 0 || nl >= sizeof name || !dec_read(&s, name, nl, err, errcap) || !dec_read(&s, sz, 8, err, errcap)) goto damaged;
        name[nl] = '\0';
        uint64_t size = 0;
        for (int i = 0; i < 8; i++) size |= (uint64_t)sz[i] << (8 * i);

        char path[1200];
        if (SDL_strcmp(name, "myfiles.db") == 0 && !have_db) {
            if (!copy_out(&s, size, snap, err, errcap)) goto done;
            have_db = true;
        } else if (SDL_strncmp(name, "pages/", 6) == 0 && safe_page_name(name + 6)) {
            SDL_snprintf(path, sizeof path, "%s%s", staged, name + 6);
            if (!copy_out(&s, size, path, err, errcap)) goto done;
            if (nnames == capnames) {
                capnames = capnames ? capnames * 2 : 64;
                names = SDL_realloc(names, (size_t)capnames * sizeof *names);
            }
            names[nnames++] = SDL_strdup(name + 6);
        } else {
            if (!copy_out(&s, size, NULL, err, errcap)) goto done; /* unknown entry from a newer version: skip */
        }
    }
    if (!s.last || s.pos != s.len) goto damaged;
    if (!have_db) goto damaged;

    /* Scans first, so every merged page row finds its image. Existing files are left alone. */
    for (int i = 0; i < nnames; i++) {
        char from[1200], to[1200];
        SDL_snprintf(from, sizeof from, "%s%s", staged, names[i]);
        SDL_snprintf(to, sizeof to, "%s%s", pages_dir, names[i]);
        if (SDL_GetPathInfo(to, NULL)) continue;
        if (SDL_RenamePath(from, to)) stats->images++;
    }

    if (sqlite3_open(db_path, &db) != SQLITE_OK) {
        fail(err, errcap, "Cannot open the database");
        goto done;
    }
    sqlite3_busy_timeout(db, 10000);
    sqlite3_stmt *att = NULL;
    if (sqlite3_prepare_v2(db, "ATTACH DATABASE ?1 AS b", -1, &att, NULL) != SQLITE_OK) goto sqlfail;
    sqlite3_bind_text(att, 1, snap, -1, SQLITE_STATIC);
    int rc = sqlite3_step(att);
    sqlite3_finalize(att);
    if (rc != SQLITE_DONE) goto sqlfail;
    if (sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) goto sqlfail;
    int *counts[] = {&stats->folders, &stats->documents, &stats->pages};
    for (int i = 0; i < 3; i++) {
        if (sqlite3_exec(db, MERGE_SQL[i], NULL, NULL, NULL) != SQLITE_OK) {
            fail(err, errcap, "Restore failed: %s", sqlite3_errmsg(db));
            sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
            goto done;
        }
        *counts[i] = sqlite3_changes(db);
    }
    /* A page this phone has without its image picks up the image from the backup. */
    if (sqlite3_exec(db,
                     "UPDATE pages SET image_file = (SELECT bp.image_file FROM b.pages bp WHERE bp.id = pages.id)"
                     " WHERE image_file = '' AND EXISTS (SELECT 1 FROM b.pages bp WHERE bp.id = pages.id AND bp.image_file <> '')",
                     NULL, NULL, NULL) != SQLITE_OK ||
        sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) {
        fail(err, errcap, "Restore failed: %s", sqlite3_errmsg(db));
        sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
        goto done;
    }
    sqlite3_exec(db, "DETACH DATABASE b", NULL, NULL, NULL);
    ok = true;
    goto done;

damaged:
    fail(err, errcap, "The backup file is damaged");
    goto done;
sqlfail:
    fail(err, errcap, "Restore failed: %s", sqlite3_errmsg(db));
done:
    sqlite3_close(db);
    if (s.io) SDL_CloseIO(s.io);
    stream_free(&s);
    for (int i = 0; i < nnames; i++) {
        char p[1200];
        SDL_snprintf(p, sizeof p, "%s%s", staged, names[i]);
        SDL_RemovePath(p); /* already moved, or not needed */
        SDL_free(names[i]);
    }
    SDL_free(names);
    SDL_RemovePath(staged);
    SDL_RemovePath(snap);
    return ok;
}

void backup_default_name(char *out, size_t cap)
{
    SDL_Time t = 0;
    SDL_DateTime dt;
    SDL_GetCurrentTime(&t);
    SDL_TimeToDateTime(t, &dt, true);
    SDL_snprintf(out, cap, "MyFiles backup %04d-%02d-%02d" BACKUP_EXTENSION, dt.year, dt.month, dt.day);
}
