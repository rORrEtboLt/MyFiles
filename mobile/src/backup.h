#ifndef MYFILES_BACKUP_H
#define MYFILES_BACKUP_H

#include <stdbool.h>
#include <stddef.h>

/* Encrypted backups: one file holding every file, document, page and scan image, that the user can
 * share anywhere (mail, WhatsApp, Drive, Dropbox) and restore on any phone.
 *
 * File format (.myfilesbackup), all integers little-endian:
 *   header (72 bytes)  "MYFILESBACKUP\0\0\0" (16) | version u32 = 1 | argon2id memory KiB u32 |
 *                      argon2id passes u32 | reserved u32 = 0 | salt (16) | nonce (24)
 *   chunks             flag u8 (0 = more follow, 1 = last) | length u32 (<= 64 KiB) | MAC (16) | ciphertext
 * The key is Argon2id(passphrase, salt). Chunks are XChaCha20-Poly1305 (Monocypher's streaming AEAD,
 * which rekeys after every chunk); each chunk's associated data is the 72-byte header plus its flag,
 * so the header, the order of the chunks and the end of the stream are all authenticated.
 *
 * The decrypted stream is a list of entries: 'F' | name length u16 | name | size u64 | bytes, ended
 * by 'E'. Entries: "myfiles.db" (a SQLite snapshot without sign-in details) and "pages/<file>" for
 * every scan image. */

#define BACKUP_EXTENSION ".myfilesbackup"
#define BACKUP_MIN_PASSPHRASE 8

typedef struct {
    int folders, documents, pages, images; /* create: what the backup holds; restore: rows added or updated */
} BackupStats;

/* Writes an encrypted backup of the database at db_path and the scans in pages_dir to out_path.
 * tmp_dir is used for the database snapshot. */
bool backup_create(const char *db_path, const char *pages_dir, const char *tmp_dir, const char *out_path,
                   const char *passphrase, BackupStats *stats, char *err, size_t errcap);

/* Decrypts in_path and merges it into the database at db_path: rows that are new, or newer in the
 * backup, are taken from it; nothing on this phone is removed unless the backup holds a newer deletion.
 * Imported rows are marked for sync. Missing scan images are copied into pages_dir. */
bool backup_restore(const char *db_path, const char *pages_dir, const char *tmp_dir, const char *in_path,
                    const char *passphrase, BackupStats *stats, char *err, size_t errcap);

/* A file name like "MyFiles backup 2026-12-07" + BACKUP_EXTENSION, for today's date. */
void backup_default_name(char *out, size_t cap);

#endif
